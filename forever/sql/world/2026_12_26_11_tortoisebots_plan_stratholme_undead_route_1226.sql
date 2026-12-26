-- stratholme_undead: map 329, 6 legs, 446 steps, 91 pull groups, 315 unit rows
-- Open the square gates before crossing, and wait for the trap gates before moving on.
-- Clear the nearby packs before approaching the magistrate, then wait for the courtyard waves.
-- Every rest row carries flag 64: the tank walks to the rest point first, also with RestWalksToPoint off.

START TRANSACTION;
SET @g_stratholme_undead := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`, QUOTE(`kind`), `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`radius` * 1000 + 0.5) AS SIGNED), `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, QUOTE(`ledge`), IFNULL(CAST(FLOOR(`stand_leash_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(CAST(FLOOR(`step_off_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(`patrol_wait_s`, 'N'), IFNULL(CAST(FLOOR(`patrol_clear_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(`pull_no_healer`, 'N'), IFNULL(`rest_hp_pct`, 'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_undead') = '361:775276716328';
SET @g_stratholme_undead := @g_stratholme_undead = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`, `idx`, `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_undead') = '313:636639795716';
SET @g_stratholme_undead := @g_stratholme_undead = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `item`, `mode`, `pick`, `object`, QUOTE(`name`), QUOTE(`how`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_leg_need` WHERE `plan` = 'stratholme_undead') = '0:0';
INSERT INTO `ai_route_skip` (`file`, `map`, `skipped`) SELECT '2026_12_26_11_tortoisebots_plan_stratholme_undead_route_1226.sql', 329, @g_stratholme_undead = 0 FROM DUAL ON DUPLICATE KEY UPDATE `skipped` = LEAST(`skipped`, @g_stratholme_undead = 0);
SELECT @g_stratholme_undead AS guard_expect_1;

-- Kill order: the Bile Spewer (10416) as fifth, after the four that were there.
UPDATE `ai_dungeon_plan` SET `kill_first` = '10393,10411,10400,10398,10416'
WHERE @g_stratholme_undead = 1 AND `plan` = 'stratholme_undead' AND `kill_first` = '10393,10411,10400,10398';

-- Leg 0
DELETE FROM `ai_dungeon_step_unit` WHERE @g_stratholme_undead = 1 AND `plan` = 'stratholme_undead' AND `leg` = 0;
DELETE FROM `ai_dungeon_step` WHERE @g_stratholme_undead = 1 AND `plan` = 'stratholme_undead' AND `leg` = 0;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 0, 'move', 0, 3612, -3644.5, 138.5, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'entrance side of gate 175368: in opening range (h-strat8)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 1, 'pull', 0, 3642.62, -3637.1, 138.34, 10.8, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '10381,10391,10390,10382', 'pull group 0'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 1, 0, 10381, 3643.23, -3637.51, 138.591, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 1, 1, 10382, 3643.23, -3637.51, 138.591, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 1, 2, 10390, 3643.23, -3637.51, 138.591, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 1, 3, 10391, 3643.23, -3637.51, 138.591, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 1, 4, 10381, 3646.56, -3637.63, 138.621, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 1, 5, 10382, 3646.56, -3637.63, 138.621, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 1, 6, 10390, 3646.56, -3637.63, 138.621, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 1, 7, 10391, 3646.56, -3637.63, 138.621, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 1, 8, 10381, 3636.14, -3636.71, 138.301, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 1, 9, 10382, 3636.14, -3636.71, 138.301, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 1, 10, 10390, 3636.14, -3636.71, 138.301, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 1, 11, 10391, 3636.14, -3636.71, 138.301, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 1, 12, 10382, 3643.65, -3629.47, 138.151, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 1, 13, 10390, 3643.65, -3629.47, 138.151, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 1, 14, 10391, 3643.65, -3629.47, 138.151, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 1, 15, 10381, 3650.12, -3643.09, 138.49, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 1, 16, 10381, 3641.48, -3647.22, 138.741, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 1, 17, 10382, 3641.48, -3647.22, 138.741, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 1, 18, 10390, 3641.48, -3647.22, 138.741, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 1, 19, 10381, 3637.64, -3628.14, 138.134, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 1, 20, 10382, 3637.64, -3628.14, 138.134, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 1, 21, 10390, 3637.64, -3628.14, 138.134, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 1, 22, 10391, 3637.64, -3628.14, 138.134, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 2, 'move', 0, 3640, -3626, 138.3, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 3, 'move', 0, 3644, -3614, 137.8, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 4, 'move', 0, 3655.5, -3622, 137.805, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 64, 0, '', 'Wake Barthilas southwest of his spawn, away from the cadavers.'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 5, 'wait_clear', 0, 3655.5, -3622, 137.805, 10, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 120, '', 'Hold for Barthilas 20054237 before the group 2 approach.'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 6, 'move', 0, 3658, -3603, 137.311, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 7, 'pull', 0, 3688.11, -3598.35, 138.14, 12.7, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10381,10382,10390,10391', 'Shoot group 2 after the Magistrate hold.'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 7, 0, 10390, 3690.67, -3600.46, 138.302, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 7, 1, 10390, 3689.68, -3594.95, 138.108, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 7, 2, 10381, 3682.41, -3601.54, 137.621, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 7, 3, 10382, 3681.87, -3594.08, 137.619, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 7, 4, 10391, 3694.5, -3603.23, 138.723, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 7, 5, 10382, 3689.37, -3607.98, 138.397, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 7, 6, 10391, 3688.26, -3586.21, 138.198, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 8, 'pull', 0, 3710.47, -3610.39, 141.27, 14.2, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '10391,10382,10390,10381', 'pull group 1'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 8, 0, 10391, 3712.61, -3613.89, 141.662, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 8, 1, 10391, 3709.9, -3605.64, 141.035, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 8, 2, 10390, 3705.13, -3612.83, 140.586, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 8, 3, 10390, 3716.41, -3604.13, 141.614, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 8, 4, 10381, 3710.51, -3620.16, 141.547, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 8, 5, 10390, 3703.67, -3618.57, 140.765, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 8, 6, 10382, 3715.07, -3597.51, 141.707, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 9, 'move', 0, 3650, -3550, 138.24, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 10, 'rest', 0, 3650, -3550, 138.24, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 11, 'move', 0, 3650, -3550, 138.24, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 12, 'pull', 0, 3630.03, -3519.15, 136.918, 10.9, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10381,10390,10391', 'pull group 3; stand pull'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 12, 0, 10391, 3630.8, -3514, 136.498, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 12, 1, 10381, 3638.63, -3521.61, 136.766, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 12, 2, 10381, 3629.4, -3526.21, 137.106, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 12, 3, 10391, 3633.91, -3511.75, 136.466, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 12, 4, 10381, 3635.68, -3525.94, 136.988, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 12, 5, 10390, 3621.5, -3514.44, 137.108, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 12, 6, 10390, 3620.27, -3520.09, 137.493, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 13, 'move', 0, 3656, -3536, 139.3, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 14, 'rest', 0, 3656, -3536, 139.3, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 15, 'move', 0, 3656, -3536, 139.3, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand (probed: sees group 13''s 10381 and 10391; the old 3662 -3540 stand had no sight, strat-ud-s1 step 16)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 16, 'pull', 0, 3648.57, -3518.19, 136.683, 67, 0, 12, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10414', 'Horror 20053954 before group 13, cover path 800539540 from the same firing stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 16, 0, 10414, 3643.8, -3519.35, 136.715, 'patrol', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 17, 'wait_clear', 0, 3656, -3536, 139.3, 8, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 120, '', 'wait for the patroller 20053954 (path 800539540): holds while its fight is within 8 yd of the stand, up to 120 s (the stand pull before it waits for the patroller to come into shot)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 18, 'move', 0, 3656, -3536, 139.3, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 19, 'rest', 0, 3656, -3536, 139.3, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 20, 'move', 0, 3656, -3536, 139.3, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand (probed: sees group 13''s 10381 and 10391; the old 3662 -3540 stand had no sight, strat-ud-s1 step 16)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 21, 'pull', 0, 3658.36, -3500.72, 136.69, 16.2, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10381,10390,10391', 'pull group 13; stand pull'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 21, 0, 10390, 3657.38, -3503.78, 136.583, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 21, 1, 10381, 3661.44, -3498.43, 136.599, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 21, 2, 10390, 3660.48, -3505.01, 136.699, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 21, 3, 10391, 3653.26, -3499.66, 136.507, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 21, 4, 10391, 3651.27, -3494.33, 136.68, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 21, 5, 10381, 3657.9, -3490.51, 136.838, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 21, 6, 10381, 3666.81, -3513.29, 136.923, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 22, 'wait_clear', 0, 3656, -3536, 139.3, 8, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 30, '', 'Regroup after group 13 before moving up to the rare'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 23, 'move', 0, 3660, -3528, 138.65, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 24, 'rest', 0, 3660, -3528, 138.65, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 25, 'move', 0, 3660, -3528, 138.65, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 26, 'pull', 0, 3680.27, -3512.37, 136.152, 5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10558', 'the rare 10558 (20057220); stand pull'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 26, 0, 10558, 3680.27, -3512.37, 136.152, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 27, 'move', 0, 3670.2, -3511, 137.3, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 28, 'rest', 0, 3670.2, -3511, 137.3, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 29, 'move', 0, 3670.2, -3511, 137.3, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand (probed: sees group 14''s 10381, 10382 and 10391; the old 3668 -3518 stand had no sight, strat-ud-s1 step 34)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 30, 'pull', 0, 3690.88, -3488.88, 132.937, 12.6, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10381,10382,10390,10391', 'pull group 14; stand pull'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 30, 0, 10382, 3691.93, -3490.7, 132.537, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 30, 1, 10391, 3686.57, -3483.44, 133.764, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 30, 2, 10390, 3694.43, -3482.54, 131.681, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 30, 3, 10390, 3698.4, -3489.43, 131.056, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 30, 4, 10381, 3686.24, -3495.98, 134.736, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 30, 5, 10382, 3698.85, -3494.28, 132.122, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 30, 6, 10391, 3679.76, -3485.78, 134.661, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 31, 'move', 0, 3656, -3508, 136.96, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'Walk to the cleared regroup point'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 32, 'rest', 0, 3656, -3508, 136.96, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'Full rest at the regroup point'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 33, 'move', 0, 3655, -3497, 136.74, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'Group 6 stand, three clear shots at 22.5 to 27.9 yd'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 34, 'pull', 0, 3644.13, -3474.2, 138.49, 5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 67117056, 0, '10405', 'Group 6, allow fallback and return to the eastern rest point'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 34, 0, 10405, 3646.34, -3472.8, 138.284, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 34, 1, 10405, 3641.66, -3472.63, 138.752, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 34, 2, 10405, 3644.4, -3477.18, 138.435, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 35, 'move', 0, 3656, -3508, 136.96, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'Walk to the cleared regroup point'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 36, 'rest', 0, 3656, -3508, 136.96, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'Full rest at the regroup point'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 37, 'move', 0, 3654, -3504, 136.86, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'Firing stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 38, 'pull', 0, 3627.5, -3493.06, 137.081, 8.1, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 67117056, 0, '10382,10390,10391', 'Group 5, allow fallback and return to the eastern rest point'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 38, 0, 10390, 3627.54, -3492.95, 137.034, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 38, 1, 10382, 3631.89, -3492.75, 137.014, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 38, 2, 10391, 3627.89, -3498.67, 136.835, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 38, 3, 10390, 3622.67, -3487.86, 137.44, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 39, 'move', 0, 3654, -3504, 136.86, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'Walk to the cleared regroup point'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 40, 'rest', 0, 3654, -3504, 136.86, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'Full rest at the regroup point'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 41, 'move', 0, 3641, -3509, 137.413, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'Only the eastern guard is in shot at home'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 42, 'pull', 0, 3615.68, -3494.61, 136.931, 5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 67117056, 0, '10381,10382,10391', 'Open on the eastern guard; if it is gone, walk to the west pair (the ghouls come too, live5: 5 kills, min 68%) and fight back east'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 42, 0, 10391, 3615.97, -3491.77, 136.805, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 42, 1, 10381, 3612.31, -3495.04, 136.794, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 42, 2, 10382, 3618.75, -3497.01, 137.193, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 43, 'move', 0, 3630.5, -3504.75, 136.859, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 64, 0, '', 'Regroup south of the Supply Crate before group 8.'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 44, 'rest', 0, 3630.5, -3504.75, 136.859, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'Full rest south of the Supply Crate.'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 45, 'move', 0, 3620, -3498, 137.41, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'Firing stand for group 8 first: the ghouls 9 yd from its 20052197 come with it'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 46, 'pull', 0, 3590.79, -3473.97, 135.111, 30, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10381,10382,10390,10391,10393', 'Group 8 before the ghouls (it assists them at home): stand pull from 45, fought at the stand (r48''s fight on the 44 point drew Banshees and the scarabs, live8: tank died, party min 0%)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 46, 0, 10390, 3590.24, -3475.11, 134.934, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 46, 1, 10391, 3586.79, -3475.41, 135.112, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 46, 2, 10391, 3594.25, -3470.98, 134.98, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 46, 3, 10381, 3597.46, -3472.57, 134.946, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 46, 4, 10390, 3584.44, -3466.19, 135.343, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 46, 5, 10393, 3585.2, -3464.97, 135.415, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 46, 6, 10382, 3596.14, -3481.59, 135.044, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 46, 7, 10390, 3591.79, -3484.97, 135.11, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 47, 'move', 0, 3630.5, -3504.75, 136.859, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 64, 0, '', 'Return south of the same crate after group 8.'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 48, 'rest', 0, 3630.5, -3504.75, 136.859, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'Full rest at the cleared street stop.'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 49, 'move', 0, 3620, -3498, 137.41, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'Firing stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 50, 'pull', 0, 3600.46, -3512.33, 137.785, 7, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10405,10558', 'Group 4 and rare 10558 if present'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 50, 0, 10405, 3605.81, -3515, 138.072, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 50, 1, 10405, 3599.83, -3512.07, 137.782, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 50, 2, 10558, 3595.75, -3509.93, 137.501, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 51, 'move', 0, 3620, -3498, 137.41, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'Walk to the cleared regroup point'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 52, 'rest', 0, 3620, -3498, 137.41, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'Full rest at the regroup point'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 53, 'move', 0, 3634, -3489, 137.41, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'Only the east ghoul home is in shot here (they usually died with group 8 at 46)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 54, 'pull', 0, 3605.26, -3487.14, 135.891, 5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 83894272, 0, '10405', 'Open on 20053601 from the east if it lived through 46; the fight comes back to 52'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 54, 0, 10405, 3606.79, -3487.57, 136.021, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 54, 1, 10405, 3603.74, -3486.7, 135.76, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 55, 'move', 0, 3582.4, -3463.5, 136.9, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 56, 'rest', 0, 3582.4, -3463.5, 136.9, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 57, 'move', 0, 3570, -3446, 137.14, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 58, 'move', 0, 3559, -3438.5, 136.5, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'gate 175353 opens before the pull'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 59, 'move', 0, 3570, -3446, 137.14, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'back to the pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 60, 'pull', 0, 3542.3, -3421.09, 135.284, 9.6, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10381,10382,10390,10391', 'pull group 9, without its two patrol ghouls; stand pull'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 60, 0, 10382, 3542.26, -3419.04, 135.031, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 60, 1, 10381, 3541.29, -3425.16, 135.546, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 60, 2, 10391, 3536.74, -3423.91, 135.678, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 60, 3, 10391, 3541.83, -3413.87, 134.467, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 60, 4, 10382, 3550.21, -3421.96, 135.874, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 60, 5, 10390, 3535.83, -3416.23, 134.661, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 60, 6, 10390, 3547.97, -3427.44, 135.729, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 61, 'move', 0, 3564, -3438, 137.33, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 62, 'rest', 0, 3564, -3438, 137.33, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 63, 'move', 0, 3564, -3438, 137.33, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 64, 'move', 0, 3559, -3438.5, 136.5, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'gate 175353 opens before the pull'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 65, 'move', 0, 3564, -3438, 137.33, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'back to the pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 66, 'pull', 0, 3546.03, -3421.11, 135.266, 8, 0, 12, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10411', 'patrol eye 20300836: stand pull, centre on its loop node 24.7 yd from the stand (path 803008360)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 66, 0, 10411, 3479.97, -3306.24, 130.478, 'patrol', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 67, 'wait_clear', 0, 3564, -3438, 137.33, 8, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 398, '', 'wait for the patroller 20300836 (path 803008360): holds while its fight is within 8 yd of the stand, up to 398 s (the stand pull before it waits for the patroller to come into shot)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 68, 'move', 0, 3564, -3438, 137.33, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 64, 0, '', 'Regroup south of the crossing.'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 69, 'rest', 0, 3564, -3438, 137.33, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'Rest to full here before taking the Horror and both ghouls.'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 70, 'move', 0, 3554.79, -3425.2, 136.945, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'fight point for the pull: at the stand, north of gate 175353 (h-strat4-1225)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 71, 'move', 0, 3554.79, -3425.2, 136.945, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 64, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 72, 'pull', 0, 3547.32, -3425.53, 135.592, 8, 0, 12, 0, 0, 0, 0, 0, NULL, 4, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 83927040, 0, '10414,10405', 'Meet the three patrols together. After plan priorities focus the Horror then ghouls. Fight back south on the tank shot.'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 72, 0, 10414, 3504.97, -3312.3, 130.53, 'patrol', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 72, 1, 10405, 3544.56, -3418.9, 135.078, 'patrol', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 72, 2, 10405, 3543.17, -3421.47, 135.277, 'patrol', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 73, 'wait_clear', 0, 3554.79, -3425.2, 136.945, 8, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 205, '', 'Check the crossing after the combined patrol fight.'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 74, 'move', 0, 3564, -3438, 137.33, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 64, 0, '', 'Stop south of the ghoul firing stand.'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 75, 'rest', 0, 3564, -3438, 137.33, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'Full rest south of the ghoul firing stand.'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 76, 'move', 0, 3558.79, -3431.2, 136.945, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 64, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 77, 'move', 0, 3558.79, -3431.2, 136.945, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 64, 0, '', 'Shoot ghoul 20053676 from the south window and fight back away from group 10.'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 77, 0, 10405, 3544.56, -3418.9, 135.078, 'patrol', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 78, 'wait_clear', 0, 3558.79, -3431.2, 136.945, 8, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 151, '', 'Hold for ghoul 20053676.'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 79, 'move', 0, 3564, -3438, 137.33, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 64, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 80, 'rest', 0, 3564, -3438, 137.33, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 81, 'move', 0, 3558.79, -3431.2, 136.945, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 64, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 82, 'move', 0, 3558.79, -3431.2, 136.945, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 64, 0, '', 'Shoot ghoul 20053650 from the south window and fight back away from group 10.'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 82, 0, 10405, 3543.17, -3421.47, 135.277, 'patrol', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 83, 'wait_clear', 0, 3558.79, -3431.2, 136.945, 8, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 228, '', 'Hold for ghoul 20053650.'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 84, 'move', 0, 3552, -3414, 136.17, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 85, 'rest', 0, 3552, -3414, 136.17, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 86, 'move', 0, 3552, -3414, 136.17, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 87, 'pull', 0, 3549.51, -3378.7, 132.762, 11.5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10381,10382,10390,10391', 'Group 10 after both ghouls and the Horror.'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 87, 0, 10391, 3550.92, -3378.58, 132.764, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 87, 1, 10391, 3546.02, -3376.33, 132.486, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 87, 2, 10382, 3545.27, -3381.85, 132.547, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 87, 3, 10390, 3550.8, -3386.03, 133.597, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 87, 4, 10390, 3551.97, -3371.45, 132.314, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 87, 5, 10381, 3546.78, -3386.96, 133.048, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 87, 6, 10382, 3554.79, -3369.68, 132.578, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 88, 'move', 0, 3550, -3382, 133.27, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 89, 'rest', 0, 3550, -3382, 133.27, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 90, 'move', 0, 3550, -3382, 133.27, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 91, 'pull', 0, 3539.46, -3348.3, 130.39, 10, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10381,10382,10390,10391', 'the formation 20052159 (the census left it out); stand pull'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 91, 0, 10381, 3539.78, -3343.31, 129.697, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 91, 1, 10382, 3534.21, -3345.59, 130.653, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 91, 2, 10390, 3544.59, -3340.91, 129.432, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 91, 3, 10390, 3535.89, -3351.38, 131.246, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 91, 4, 10390, 3540.67, -3351.09, 130.451, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 91, 5, 10391, 3537.68, -3355.87, 131.341, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 91, 6, 10391, 3543.4, -3349.95, 129.913, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 92, 'move', 0, 3552, -3378, 133.15, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 93, 'rest', 0, 3552, -3378, 133.15, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 94, 'move', 0, 3552, -3378, 133.15, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 95, 'pull', 0, 3573.84, -3345.83, 129.35, 12.7, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10382,10390,10391', 'pull group 12; stand pull'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 95, 0, 10382, 3574.97, -3343.18, 128.983, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 95, 1, 10382, 3569.41, -3346.16, 129.924, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 95, 2, 10382, 3578.67, -3347.97, 129.653, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 95, 3, 10391, 3580, -3340.8, 128.446, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 95, 4, 10390, 3564.66, -3347.12, 129.834, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 95, 5, 10390, 3563.91, -3351.76, 130.562, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 95, 6, 10391, 3585.29, -3343.82, 128.051, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 96, 'move', 0, 3562, -3352, 130.85, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 97, 'rest', 0, 3562, -3352, 130.85, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 98, 'move', 0, 3562, -3352, 130.85, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 99, 'pull', 0, 3561.08, -3317.72, 130.117, 12, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10381,10382,10390,10391', 'pull group 11; stand pull'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 99, 0, 10391, 3560.96, -3317.32, 130.233, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 99, 1, 10391, 3565.04, -3320.28, 130.093, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 99, 2, 10381, 3560.17, -3312.98, 130.42, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 99, 3, 10382, 3562.86, -3324.1, 129.675, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 99, 4, 10390, 3554.91, -3311.05, 130.428, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 99, 5, 10390, 3551.75, -3318.7, 129.777, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 99, 6, 10381, 3571.87, -3319.62, 130.192, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 100, 'move', 0, 3562, -3352, 130.85, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 101, 'rest', 0, 3562, -3352, 130.85, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 102, 'move', 0, 3562, -3352, 130.85, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 103, 'pull', 0, 3550.54, -3329.76, 129.357, 8, 0, 12, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10405', 'patrol ghoul 20053674: stand pull, centre on its loop node 25.0 yd from the stand (path 800536740)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 0, 103, 0, 10405, 3503.71, -3314.55, 130.348, 'patrol', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 104, 'wait_clear', 0, 3562, -3352, 130.85, 8, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 120, '', 'wait for the patroller 20053674 (path 800536740): holds while its fight is within 8 yd of the stand, up to 120 s (the stand pull before it waits for the patroller to come into shot)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 105, 'move', 0, 3551.67, -3377.87, 133.043, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 106, 'move', 0, 3550.07, -3390.4, 133.761, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 107, 'move', 0, 3547.93, -3409.6, 135.077, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 108, 'move', 0, 3550.6, -3425.6, 136.536, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 109, 'move', 0, 3563.7, -3443.3, 136.71, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'between the gates: 175353 opens, then 175352'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 110, 'move', 0, 3578.6, -3456, 136.3, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 111, 'move', 0, 3602.56, -3478.48, 135.385, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 112, 'move', 0, 3673.8, -3500, 136.154, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 113, 'move', 0, 3654.6, -3526.93, 137.654, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 0, 114, 'move', 0, 3668, -3612, 138, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path: inside the 10 yd that wakes Magistrate Barthilas'
FROM DUAL WHERE @g_stratholme_undead = 1;

-- Leg 1
DELETE FROM `ai_dungeon_step_unit` WHERE @g_stratholme_undead = 1 AND `plan` = 'stratholme_undead' AND `leg` = 1;
DELETE FROM `ai_dungeon_step` WHERE @g_stratholme_undead = 1 AND `plan` = 'stratholme_undead' AND `leg` = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 0, 'move', 0, 3654.6, -3526.93, 137.654, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 1, 'move', 0, 3667.67, -3506.4, 136.801, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 2, 'move', 0, 3673.8, -3500, 136.154, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 3, 'move', 0, 3656, -3500, 136.79, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 4, 'move', 0, 3638, -3500, 137.23, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 5, 'move', 0, 3620, -3494, 137.45, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 6, 'move', 0, 3606, -3480, 135.7, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 7, 'move', 0, 3578, -3452, 136.59, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 8, 'move', 0, 3564, -3438, 137.33, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 9, 'move', 0, 3554, -3424, 136.79, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 10, 'move', 0, 3550, -3406, 134.96, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 11, 'move', 0, 3550, -3388, 133.95, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 12, 'move', 0, 3554, -3370, 132.75, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 13, 'move', 0, 3568, -3358, 131.54, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 14, 'move', 0, 3582, -3346, 129.19, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 15, 'move', 0, 3598, -3340, 127.08, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 16, 'rest', 0, 3598, -3340, 127.08, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest before the scarlet trap'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 17, 'move', 0, 3616, -3340, 125.07, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 18, 'wait_object', 175350, 3622, -3336, 124.5, 40, 0, 1, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 120, '', 'wait: scarlet trap gate opens'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 19, 'move', 0, 3630, -3340, 124.85, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 20, 'rest', 0, 3630, -3340, 124.85, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 21, 'move', 0, 3630, -3340, 124.85, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 22, 'pull', 0, 3662.99, -3324.82, 123.759, 8.4, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10382,10390,10391', 'road pull group 6 (old leg 1 row 10); stand pull'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 22, 0, 10391, 3664.58, -3325.37, 123.532, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 22, 1, 10390, 3666.9, -3322.76, 123.613, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 22, 2, 10390, 3661.63, -3329.61, 123.558, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 22, 3, 10382, 3667.63, -3328.37, 123.758, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 22, 4, 10382, 3658.89, -3320.39, 123.878, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 22, 5, 10382, 3664.81, -3319.01, 124.366, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 22, 6, 10391, 3656.47, -3328.22, 123.607, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 23, 'move', 0, 3638, -3324, 124.28, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 24, 'move', 0, 3644, -3326, 124.16, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 25, 'rest', 0, 3644, -3326, 124.16, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 26, 'move', 0, 3644, -3326, 124.16, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 27, 'pull', 0, 3664.55, -3325.79, 123.646, 8, 0, 12, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10405', 'patrol ghoul 20053299 (old leg 1 row 11): stand pull, centre on its loop node 25.2 yd from the stand (path 800532990)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 27, 0, 10405, 3698.03, -3400.21, 132.125, 'patrol', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 28, 'wait_clear', 0, 3644, -3326, 124.16, 8, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 162, '', 'wait for the patroller 20053299 (path 800532990): holds while its fight is within 8 yd of the stand, up to 162 s (the stand pull before it waits for the patroller to come into shot)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 29, 'move', 0, 3644, -3326, 124.16, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 30, 'rest', 0, 3644, -3326, 124.16, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 31, 'move', 0, 3640, -3320, 124.7, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 32, 'pull', 0, 3661.5, -3333, 124.126, 8, 0, 12, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10414', 'patrol horror 20053953 (old leg 1 row 13): stand pull, centre on its loop node 25.1 yd from the stand (path 800539530)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 32, 0, 10414, 3715.01, -3257.74, 127.507, 'patrol', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 33, 'wait_clear', 0, 3640, -3320, 124.7, 8, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 213, '', 'wait for the patroller 20053953 (path 800539530): holds while its fight is within 8 yd of the stand, up to 213 s (the stand pull before it waits for the patroller to come into shot)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 34, 'move', 0, 3650, -3332, 124.13, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 35, 'rest', 0, 3650, -3332, 124.13, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 36, 'move', 0, 3650, -3332, 124.13, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 37, 'pull', 0, 3676.02, -3357.74, 126.564, 11.1, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10381,10382,10390,10391', 'road pull group 5 (old leg 1 row 9); stand pull'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 37, 0, 10391, 3675.72, -3355.71, 126.064, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 37, 1, 10381, 3682.73, -3357.95, 127.543, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 37, 2, 10390, 3680.7, -3363.56, 128.021, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 37, 3, 10390, 3670.59, -3352.4, 125.407, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 37, 4, 10382, 3667.95, -3359.68, 125.976, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 37, 5, 10382, 3674.54, -3366.41, 127.147, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 37, 6, 10391, 3679.91, -3348.5, 125.79, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 38, 'move', 0, 3656, -3326, 124.01, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 39, 'rest', 0, 3656, -3326, 124.01, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 40, 'move', 0, 3656, -3326, 124.01, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 41, 'pull', 0, 3683.75, -3334.07, 125.32, 5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10558', 'the rare 10558 (20057222); stand pull'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 41, 0, 10558, 3683.75, -3334.07, 125.32, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 42, 'move', 0, 3662, -3320, 124.51, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 43, 'rest', 0, 3662, -3320, 124.51, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 44, 'move', 0, 3662, -3320, 124.51, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 45, 'pull', 0, 3682.09, -3293.92, 127.792, 12.3, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10381,10382,10390,10391,10405', 'road pull group 7 (old leg 1 row 11), without its patrol ghoul 20053299; stand pull'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 45, 0, 10405, 3683.03, -3292.63, 127.867, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 45, 1, 10381, 3682.91, -3292.13, 127.906, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 45, 2, 10391, 3679.71, -3291.16, 127.943, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 45, 3, 10390, 3681.62, -3298.35, 127.457, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 45, 4, 10381, 3686.92, -3295.15, 128.064, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 45, 5, 10391, 3676.31, -3295.03, 127.757, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 45, 6, 10390, 3687.3, -3303.76, 127.508, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 45, 7, 10382, 3678.92, -3283.11, 127.833, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 46, 'move', 0, 3672, -3294, 128.31, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 47, 'rest', 0, 3672, -3294, 128.31, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 48, 'move', 0, 3672, -3294, 128.31, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 49, 'pull', 0, 3672.06, -3264.63, 127.877, 5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10405', 'road pull group 8 (old leg 1 row 12); stand pull'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 49, 0, 10405, 3671.39, -3266.41, 127.872, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 49, 1, 10405, 3672.73, -3262.85, 127.883, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 50, 'move', 0, 3700, -3276, 129.09, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 51, 'rest', 0, 3700, -3276, 129.09, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 52, 'move', 0, 3700, -3276, 129.09, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 53, 'pull', 0, 3731.99, -3262.38, 128.617, 8.5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10381,10382,10390,10391', 'road pull group 10 (old leg 1 row 14); stand pull'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 53, 0, 10391, 3731.19, -3263.01, 128.295, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 53, 1, 10390, 3736.98, -3263.34, 129.114, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 53, 2, 10390, 3730.61, -3256.88, 128.189, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 53, 3, 10382, 3734.98, -3267.27, 129.133, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 53, 4, 10391, 3727.8, -3266.88, 128.444, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 53, 5, 10382, 3725.71, -3262.73, 127.86, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 53, 6, 10381, 3736.66, -3256.57, 129.281, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 54, 'move', 0, 3688.5, -3352.5, 128.03, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the citizen stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 55, 'rest', 0, 3688.5, -3352.5, 128.03, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'Full rest at the citizen stand after group 10'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 56, 'move', 0, 3682, -3359, 128.135, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'West citizen stand: both shots clear at 22.4 and 23.4 yd, group 3 homes 30.9 yd away'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 57, 'pull', 0, 3697.14, -3375.85, 131.311, 5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 16785408, 0, '10384,10385', 'The citizen pair at 3697 -3375 before group 3: live7 (fight on the 166 rest) and live8 (at the stand) both had them join 168; replaces the pooled rare 10558''s plain pull'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 57, 0, 10384, 3697.62, -3374.77, 131.246, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 57, 1, 10385, 3697.62, -3374.77, 131.246, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 57, 2, 10384, 3696.66, -3376.94, 131.376, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 57, 3, 10385, 3696.66, -3376.94, 131.376, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 58, 'rest', 0, 3681, -3352, 126.5, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'Full rest and northwest return point for group 3'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 59, 'move', 0, 3686, -3373, 129.41, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'Short west walk from 166 (live6 wiped on the longer walk south); 20052174 and 20053010 in shot at home'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 60, 'pull', 0, 3694.19, -3393.39, 131.92, 8.3, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 83894272, 0, '10390,10391,10381', 'Wait for patrol clearance and fight group 3 back on the 166 rest (r49''s fight at the stand drew the citizens too, live8: tank killed by a Spectral Citizen, party min 15%)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 60, 0, 10391, 3693.51, -3391.12, 131.853, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 60, 1, 10391, 3692.67, -3397.77, 132.193, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 60, 2, 10390, 3698.26, -3396.78, 132.03, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 60, 3, 10390, 3692.79, -3387.9, 131.515, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 60, 4, 10381, 3688.14, -3393.81, 132.071, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 60, 5, 10381, 3689.05, -3388.88, 131.576, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 60, 6, 10381, 3701.04, -3390.68, 132.005, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 61, 'rest', 0, 3681, -3352, 126.5, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'Full rest on the west side after group 3'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 62, 'move', 0, 3686, -3373, 129.41, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'Read the crossing from the same west stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 63, 'pull', 0, 3690.87, -3384.11, 130.933, 8, 0, 12, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10405', 'Ghoul 20053290 at node 11, read the crossing only after group 3'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 63, 0, 10405, 3720.41, -3467.63, 129.765, 'patrol', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 64, 'move', 0, 3685.75, -3379.77, 129.879, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'Walk onto node 10 of the Eye path after the crossing ghoul'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 65, 'pull', 0, 3688.91, -3384.86, 131.1, 8, 0, 12, 0, 0, 0, 0, 0, NULL, NULL, NULL, 120, NULL, NULL, NULL, NULL, NULL, 2147491840, 120, '10411', 'Eye 20300837, follow the return lane six yards toward node 9 before the stealth hold'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 65, 0, 10411, 3602.92, -3488.06, 135.879, 'patrol', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 66, 'pull', 0, 3690.04, -3412.1, 133.13, 5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '10405', 'pull group 4'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 66, 0, 10405, 3691.85, -3411.13, 133.07, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 66, 1, 10405, 3688.22, -3413.07, 133.199, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 67, 'pull', 0, 3715.36, -3438.74, 129.51, 5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '10405', 'pull group 2'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 67, 0, 10405, 3715.36, -3438.74, 129.506, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 68, 'pull', 0, 3729.35, -3455.73, 130.31, 5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '10405', 'pull group 1'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 68, 0, 10405, 3728.83, -3453.79, 130.257, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 68, 1, 10405, 3729.88, -3457.67, 130.372, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 69, 'move', 0, 3717.44, -3266.85, 129.536, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 70, 'move', 0, 3709, -3269.07, 129.578, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 71, 'move', 0, 3693.27, -3288.53, 129.011, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 72, 'move', 0, 3693.87, -3299, 128.815, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 73, 'move', 0, 3690.01, -3309.35, 127.596, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 74, 'move', 0, 3680.2, -3321.33, 125.689, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 75, 'move', 0, 3680.2, -3322.13, 125.512, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 76, 'move', 0, 3680.47, -3328, 124.965, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 77, 'move', 0, 3682.6, -3343.47, 126.156, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 78, 'move', 0, 3690, -3353.52, 128.405, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 79, 'move', 0, 3690.75, -3356.91, 129.816, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 80, 'move', 0, 3696.35, -3375.57, 132.061, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 81, 'move', 0, 3693.35, -3376.01, 131.175, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 82, 'move', 0, 3714.77, -3433.52, 130.935, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 83, 'move', 0, 3714.21, -3449.71, 130.099, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 84, 'move', 0, 3708.87, -3476, 130.191, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 85, 'move', 0, 3673.8, -3500, 136.154, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 86, 'move', 0, 3654.6, -3526.93, 137.654, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 87, 'move', 0, 3655.4, -3531.47, 138.277, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 88, 'move', 0, 3667.4, -3568, 138.037, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 89, 'move', 0, 3710.6, -3595.2, 141.444, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 90, 'move', 0, 3726.95, -3598.12, 142.674, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 91, 'move', 0, 3755.93, -3588, 143.225, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 92, 'move', 0, 3778.77, -3586.75, 143.784, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 93, 'move', 0, 3794, -3602, 145.42, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 94, 'rest', 0, 3794, -3602, 145.42, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 95, 'move', 0, 3794, -3602, 145.42, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 96, 'pull', 0, 3814.97, -3626.9, 145.382, 9.7, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10413,10464', 'the pair 10413/10464 (old leg 3 pull group 10); stand pull'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 96, 0, 10413, 3823.52, -3625.72, 145.561, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 96, 1, 10464, 3806.42, -3628.08, 145.202, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 97, 'rest', 0, 3794, -3602, 145.42, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'Full rest on the landing and fight point for the step 382 pack'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 98, 'move', 0, 3799.5, -3627.9, 145.35, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'Fire on 20053729 with followers held back on the landing at 95.'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 99, 'pull', 0, 3807.68, -3650.65, 147.2, 5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 83894272, 0, '10407,10406', 'Step 382 pack (20053706, 20053729, 20053698) before the gargoyle walk; fight back on the landing'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 99, 0, 10406, 3811.01, -3651.6, 147.239, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 99, 1, 10407, 3807.41, -3646.83, 146.999, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 99, 2, 10406, 3804.63, -3653.52, 147.376, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 100, 'rest', 0, 3794, -3602, 145.42, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'Full rest and fight point for 20053803'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 101, 'move', 0, 3797.4, -3630, 145.8, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'West of the gap between the two Banshees on path 800538030'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 102, 'pull', 0, 3840, -3640, 145, 76, 0, 12, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 83894272, 0, '10408,10409', 'Keep the full loop read but shoot 20053803 from the west and return to the landing'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 102, 0, 10408, 3824.23, -3617.32, 145.299, 'patrol', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 102, 1, 10409, 3824.23, -3617.32, 145.299, 'patrol', 'pool stand-in 25215212 for the gargoyle'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 103, 'wait_clear', 0, 3794, -3602, 145.42, 8, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 203, '', 'Hold at the landing while 20053803 is fighting nearby'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 104, 'move', 0, 3794, -3602, 145.42, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'Regroup on the west landing'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 105, 'rest', 0, 3794, -3602, 145.42, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'Regroup on the west landing'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 106, 'move', 0, 3796.5, -3624, 145.711, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'Shoot across the west turn away from the hall Banshee'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 107, 'pull', 0, 3828.63, -3621.47, 145.532, 96, 0, 12, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 83894272, 0, '10408,10409', 'Return the gargoyle to the west landing without walking into the hall'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 107, 0, 10408, 3897.53, -3682.29, 141.72, 'patrol', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 107, 1, 10409, 3897.53, -3682.29, 141.72, 'patrol', 'pool stand-in 25215196 for the gargoyle'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 108, 'wait_clear', 0, 3794, -3602, 145.42, 8, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 236, '', 'Regroup on the west landing'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 109, 'move', 0, 3794, -3602, 145.42, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'Regroup on the west landing'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 110, 'rest', 0, 3794, -3602, 145.42, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'Regroup on the west landing'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 111, 'move', 0, 3798, -3626, 145.4, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'Live5 stand that shot 20053801 (the r39 west turn never saw it in 600 s); 32.8 yd from the step 382 pack, the first hall Banshee can join'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 112, 'pull', 0, 3840, -3600, 145, 86, 0, 12, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 83894272, 0, '10408,10409', 'Return the gargoyle to the west landing without walking into the hall'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 112, 0, 10408, 3872.85, -3525.79, 138.397, 'patrol', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 112, 1, 10409, 3872.85, -3525.79, 138.397, 'patrol', 'pool stand-in 25215204 for the gargoyle'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 113, 'wait_clear', 0, 3794, -3602, 145.42, 8, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 149, '', 'Regroup on the west landing'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 114, 'move', 0, 3778.77, -3586.75, 143.784, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'Stage and regroup on the cleared approach before the hall'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 115, 'rest', 0, 3778.77, -3586.75, 143.784, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'Stage and regroup on the cleared approach before the hall'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 116, 'move', 0, 3812, -3616, 145.64, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'Hall firing stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 117, 'pull', 0, 3836.66, -3619.58, 145.114, 5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 67117056, 0, '10463', 'pull group 18, allow fallback and return to the rest point'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 117, 0, 10463, 3836.66, -3619.58, 145.114, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 118, 'move', 0, 3808, -3614, 145.73, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'Regroup on cleared ground before the hall firing move'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 119, 'rest', 0, 3808, -3614, 145.73, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'Full rest and return point outside the next hall pack'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 120, 'move', 0, 3816, -3627, 145.47, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 121, 'pull', 0, 3842.06, -3634.63, 146.44, 5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 67117056, 0, '10406', 'pull group 9, the Ghoul Raveners 20053709 and 20053716, allow fallback and return to the rest point'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 121, 0, 10406, 3844.09, -3632.58, 146.628, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 121, 1, 10406, 3840.03, -3636.68, 146.248, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 122, 'move', 0, 3794, -3602, 145.42, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'Regroup on cleared ground before the hall firing move'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 123, 'rest', 0, 3794, -3602, 145.42, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'Full rest and return point outside the next hall pack'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 124, 'move', 0, 3825, -3616, 145.4, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'Hall firing stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 125, 'pull', 0, 3832.49, -3590.92, 145.262, 5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 67117056, 0, '10406,10407', 'pull group 16, allow fallback and return to the rest point'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 125, 0, 10406, 3835.02, -3591.73, 145.058, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 125, 1, 10407, 3832.02, -3588.27, 145.217, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 125, 2, 10407, 3830.42, -3592.75, 145.511, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 126, 'move', 0, 3808, -3614, 145.73, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'Regroup on cleared ground before the hall firing move'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 127, 'rest', 0, 3808, -3614, 145.73, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'Full rest and return point outside the next hall pack'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 128, 'move', 0, 3818, -3624.5, 145.47, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 129, 'pull', 0, 3828.49, -3646.93, 145.92, 5, 0, 20, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 67117056, 0, '10413,10463', 'pull group 8, 20054253 and 20053931, allow fallback and return to the rest point'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 129, 0, 10463, 3826.44, -3646.11, 145.951, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 129, 1, 10413, 3830.55, -3647.74, 145.88, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 130, 'move', 0, 3808, -3614, 145.73, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'Regroup on cleared ground before the hall firing move'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 131, 'rest', 0, 3808, -3614, 145.73, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'Full rest and return point outside the next hall pack'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 132, 'move', 0, 3827, -3614, 145.4, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'Hall firing stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 133, 'pull', 0, 3853.56, -3612.3, 145.164, 5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 67117056, 0, '10398,10400', 'pull group 19, allow fallback and return to the rest point'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 133, 0, 10398, 3854.3, -3609.99, 144.861, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 133, 1, 10400, 3852.82, -3614.61, 145.467, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 134, 'move', 0, 3830, -3606, 145.85, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 135, 'rest', 0, 3830, -3606, 145.85, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 136, 'move', 0, 3830, -3606, 145.85, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 137, 'pull', 0, 3838.78, -3608.24, 145.114, 8, 0, 12, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10409,10408,10809', 'patrol trio 20053805/20053806/20053807 with the rare Stonespine: stand pull from group 15''s stand 3830 -3606, centre on its loop node 9.1 yd from the stand (strat-ud-s4: never in sight of 3810 -3616 in 600 s, then walked into group 14 at step 248)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 137, 0, 10409, 4058.86, -3530.33, 122.247, 'patrol', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 137, 1, 10408, 4058.86, -3530.33, 122.247, 'patrol', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 137, 2, 10809, 4058.86, -3530.33, 122.247, 'patrol', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 138, 'wait_clear', 0, 3830, -3606, 145.85, 8, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 476, '', 'wait for the patroller 20053805/20053806/20053807 (path 800538050): holds while its fight is within 8 yd of the stand, up to 476 s (the stand pull before it waits for the patroller to come into shot)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 139, 'rest', 0, 3830, -3606, 145.85, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 140, 'pull', 0, 3843.98, -3604.26, 144.542, 8, 0, 12, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10411', 'patrol eye 20300838: stand pull from group 15''s stand, centre on its loop node 14.1 yd from the stand (strat-ud-s4: its 1517 yd lap kept it out of sight of 3780 -3590 for 600 s)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 140, 0, 10411, 4068.42, -3534.96, 122.797, 'patrol', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 141, 'wait_clear', 0, 3830, -3606, 145.85, 8, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 600, '', 'wait for the patroller 20300838 (path 803008380): holds while its fight is within 8 yd of the stand, up to 600 s (the stand pull before it waits for the patroller to come into shot)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 142, 'move', 0, 3830, -3606, 145.85, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 143, 'rest', 0, 3830, -3606, 145.85, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 144, 'move', 0, 3830, -3606, 145.85, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 145, 'pull', 0, 3857.67, -3586.82, 142.257, 6.1, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10412,10463', 'pull group 15 (old leg 1 row 50); stand pull'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 145, 0, 10412, 3853.99, -3590.34, 142.523, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 145, 1, 10463, 3861.35, -3583.3, 141.99, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 146, 'move', 0, 3846, -3590, 143.52, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 147, 'rest', 0, 3846, -3590, 143.52, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 148, 'move', 0, 3846, -3590, 143.52, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 149, 'pull', 0, 3872.36, -3565.96, 138.63, 9.1, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10413,10464', 'pull group 13 (old leg 1 row 48); stand pull'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 149, 0, 10413, 3869.79, -3573.63, 139.894, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 149, 1, 10464, 3874.94, -3558.29, 137.367, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 150, 'move', 0, 3848, -3588, 143.27, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 151, 'rest', 0, 3848, -3588, 143.27, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 152, 'move', 0, 3848, -3588, 143.27, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 153, 'pull', 0, 3854.75, -3557.1, 140.003, 5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10398,10412', 'pull group 14 (old leg 1 row 49); stand pull'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 153, 0, 10412, 3855.54, -3557.05, 139.7, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 153, 1, 10398, 3855.52, -3560.36, 140.537, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 153, 2, 10398, 3853.18, -3553.89, 139.772, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 154, 'move', 0, 3866, -3566, 139.33, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 155, 'rest', 0, 3866, -3566, 139.33, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 156, 'move', 0, 3868, -3553, 137.61, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 64, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 157, 'pull', 0, 3878.66, -3534.6, 138.515, 7.4, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 83894272, 0, '10398,10400,10413', 'Group 12 from the near side, shoot then fight back at 153 before Nerubenkan.'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 157, 0, 10400, 3874.31, -3530.61, 138.431, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 157, 1, 10398, 3881.51, -3529.74, 139.191, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 157, 2, 10413, 3873.09, -3535.47, 137.948, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 157, 3, 10398, 3884.31, -3536.34, 138.722, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 157, 4, 10400, 3880.09, -3540.83, 138.284, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 158, 'move', 0, 3864.1, -3561.52, 139.079, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 159, 'boss', 10437, 3854.98, -3528.84, 144.293, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 262144, 0, '', 'boss'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 159, 0, 10437, 3854.98, -3528.84, 144.293, 'boss', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 160, 'wait_object', 175379, 3851.7, -3522.96, 144.213, 40, 0, 1, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 120, '', 'Wait for the scripted door to open'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 161, 'pull', 0, 3838.87, -3498.28, 141.89, 8.9, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '10399', 'pull group 11'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 161, 0, 10399, 3839.72, -3500.14, 144.293, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 161, 1, 10399, 3843.42, -3492.81, 141.293, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 161, 2, 10399, 3831.76, -3498.69, 141.293, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 161, 3, 10399, 3832.5, -3503.44, 141.294, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 1, 161, 4, 10399, 3846.93, -3496.3, 141.293, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 1, 162, 'move', 0, 3852.7, -3526.75, 144.274, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;

-- Leg 2
DELETE FROM `ai_dungeon_step_unit` WHERE @g_stratholme_undead = 1 AND `plan` = 'stratholme_undead' AND `leg` = 2;
DELETE FROM `ai_dungeon_step` WHERE @g_stratholme_undead = 1 AND `plan` = 'stratholme_undead' AND `leg` = 2;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 0, 'move', 0, 3882.67, -3541.33, 138.174, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 1, 'move', 0, 3904, -3545, 136.58, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'close before the undead trap'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 2, 'rest', 0, 3904, -3545, 136.58, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest before the undead trap'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 3, 'move', 0, 3922.77, -3547.92, 134.288, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 4, 'wait_object', 175354, 3931, -3549, 133.5, 40, 0, 1, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 120, '', 'wait: undead trap gate opens'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 5, 'move', 0, 3928, -3549, 134, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path (boss row moved to seq 72: he stands further on)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 5, 0, 10435, 3663.23, -3619.14, 137.984, 'boss', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 6, 'wait_clear', 0, 3922.77, -3547.92, 134.288, 20, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 90, '', 'hold at the start''s path point, 36.8 yd from group 0, until no hostile is within 20 yd (stratud-r4b step 261: the scripted Plagued Rat swarm 10441, t=10-45 s; its fight by the group 0 stand drew group 0, the banshee and group 1, rest paused at 94/56/42)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 7, 'rest', 0, 3922.77, -3547.92, 134.288, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 64, 0, '', 'rest after the rat swarm to the ordinary lines, 36.8 yd from group 0 (stratud-r15a step 274: the full rest capped at 60 s at 82/68/89 % and paused; the full rest at the group 0 stand follows)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 8, 'move', 0, 3917.14, -3547.04, 134.976, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'Regroup at the previous safe point before the firing move'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 9, 'rest', 0, 3917.14, -3547.04, 134.976, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'Full rest and fight point behind the Maleki firing stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 10, 'move', 0, 3937, -3548, 133.12, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 11, 'pull', 0, 3954.89, -3565.85, 130.02, 5, 0, 7, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 100, NULL, 83894400, 0, '10398,10400', 'Shoot from the stand and fight back at the preceding rest point.'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 11, 0, 10398, 3955.43, -3568.09, 129.926, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 11, 1, 10400, 3956.98, -3564.79, 129.275, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 11, 2, 10398, 3952.27, -3564.68, 130.852, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 12, 'move', 0, 3942.46, -3555.78, 131.3, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 13, 'rest', 0, 3942.46, -3555.78, 131.3, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 14, 'move', 0, 3942.46, -3555.78, 131.3, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 15, 'pull', 0, 3960.2, -3556.98, 128.617, 9, 0, 12, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10408,10409,10464', 'patrol gargoyle 20053797 (path 800537970) and the banshee 20054415 (lane 800544150, node 2 8.5 yd off the centre, 24.3 yd from the stand): stand pull, each shot near the centre'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 15, 0, 10408, 3985.92, -3543.39, 124.898, 'patrol', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 15, 1, 10464, 3972, -3567.57, 126.131, 'patrol', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 15, 2, 10409, 3985.92, -3543.39, 124.898, 'patrol', 'pool stand-in 25215188 for the gargoyle'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 16, 'wait_clear', 0, 3942.46, -3555.78, 131.3, 8, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 421, '', 'wait for the patroller 20053797 (path 800537970): holds while its fight is within 8 yd of the stand, up to 421 s (the stand pull before it waits for the patroller to come into shot)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 17, 'move', 0, 3937, -3548, 133.12, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'Regroup at the previous safe point before the firing move'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 18, 'rest', 0, 3937, -3548, 133.12, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'Full rest and fight point behind the Maleki firing stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 19, 'move', 0, 3946, -3554.1, 131.629, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 64, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 20, 'pull', 0, 3970.55, -3546.59, 126.49, 5.1, 0, 22, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 67117184, 0, '10407,10406', 'Group 1, allow fallback and fight back at seq 14, path clearance 22 yd'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 20, 0, 10406, 3971.61, -3543.55, 126.368, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 20, 1, 10407, 3966.53, -3546.19, 127.225, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 20, 2, 10407, 3973.51, -3550.02, 125.891, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 21, 'move', 0, 3937, -3548, 133.12, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'Return to the group 1 fight point without waiting at the exposed shot for group 3'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 22, 'move', 0, 3942.46, -3555.78, 131.3, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'Regroup at the previous safe point before the firing move'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 23, 'rest', 0, 3942.46, -3555.78, 131.3, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'Full rest and fight point behind the Maleki firing stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 24, 'move', 0, 3959, -3559, 129.349, 0, 0, 2, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 64, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 25, 'pull', 0, 3972.17, -3587.59, 128.57, 5, 0, 8, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 67117184, 0, '10405', 'Group 3, allow fallback and fight back at seq 19, path clearance 8 yd'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 25, 0, 10405, 3971.39, -3583.59, 128.364, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 25, 1, 10405, 3972.95, -3591.59, 128.776, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 26, 'move', 0, 3970, -3561, 126.691, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 27, 'rest', 0, 3970, -3561, 126.691, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 28, 'move', 0, 3964, -3579, 129.521, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 29, 'pull', 0, 3981.35, -3597.16, 128.797, 3, 0, 12, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 16785536, 0, '10412', 'Shoot lone crawler 20053899 near node 2 from 3964 -3579 before group 12. Keep 12 yd clear along the pull and never walk in.'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 29, 0, 10412, 3985.15, -3588.23, 127.607, 'patrol', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 30, 'wait_clear', 0, 3964, -3579, 129.521, 8, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 180, '', 'wait for the patroller 20053899 (path 800538990): holds while its fight is within 8 yd of the stand, up to 180 s'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 31, 'move', 0, 3972, -3563, 126.49, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 32, 'rest', 0, 3972, -3563, 126.49, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 33, 'move', 0, 3972, -3563, 126.49, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 64, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 34, 'pull', 0, 3996.18, -3561.07, 125.51, 6.6, 0, 22, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8320, 0, '10463,10412', 'Group 12. Northern stand, 22 yd way clearance for the Crypt Beast lane. Keep the patrol guard.'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 34, 0, 10463, 3997.02, -3566.96, 126.309, 'patrol', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 34, 1, 10412, 3995.33, -3555.18, 124.711, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 35, 'wait_clear', 0, 3972, -3563, 126.49, 8, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 180, '', 'wait for the patroller 20054268 (path 800542680): holds while its fight is within 8 yd of the stand, up to 180 s'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 36, 'move', 0, 3974.75, -3581.75, 127.923, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 37, 'rest', 0, 3974.75, -3581.75, 127.923, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 38, 'move', 0, 3974.75, -3581.75, 127.923, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 39, 'pull', 0, 3997.04, -3588.57, 128.426, 3, 0, 22, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10413', 'Group 4 from 3974.75 -3581.75 north of crate 30039190. Shoot Crypt Beast 20053905 near its west node with banshee 20054287 following.'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 39, 0, 10413, 3997.04, -3588.57, 128.426, 'patrol', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 39, 1, 10464, 3993.2, -3602.72, 128.873, 'patrol', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 40, 'wait_clear', 0, 3974.75, -3581.75, 127.923, 8, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 180, '', 'wait for the patrollers 20053905 and 20054287 (paths 800539050, 800542870): holds while their fight is within 8 yd of the stand, up to 180 s'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 41, 'move', 0, 3980, -3589.65, 128.1, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 42, 'rest', 0, 3980, -3589.65, 128.1, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 43, 'move', 0, 3980, -3589.65, 128.1, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 44, 'pull', 0, 4008.57, -3594.09, 130.41, 5, 0, 22, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10405,10406', 'pull group 5: stand pull from 3980.0 -3589.65 (27.2-32.1 yd, 18.9 yd off the gargoyle 20053795 lane; stratud-r14a: its plain pull drew group 7 and the banshee 20054252, 7 deaths)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 44, 0, 10405, 4006.36, -3596.17, 130.203, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 44, 1, 10406, 4011.42, -3596.38, 130.905, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 44, 2, 10406, 4007.92, -3589.73, 130.129, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 45, 'rest', 0, 3980, -3589.65, 128.1, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 46, 'move', 0, 3980, -3589.65, 128.1, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 47, 'pull', 0, 4000.42, -3580, 127.83, 5, 0, 12, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10408,10409', 'patrol gargoyle 20053795 (path 800537950, runs ~40 s a lap through every yard stand): stand pull from 3980.0 -3589.65, shot within 5 yd of 4000.4 -3580.0 (22.6 yd), 23 yd or more from every living pack'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 47, 0, 10408, 4048.21, -3520.04, 121.658, 'patrol', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 47, 1, 10409, 4048.21, -3520.04, 121.658, 'patrol', 'pool stand-in 25215180 for the gargoyle'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 48, 'wait_clear', 0, 3980, -3589.65, 128.1, 8, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 180, '', 'wait for the patroller 20053795 (path 800537950): holds while its fight is within 8 yd of the stand, up to 180 s (one walking lap; the stand pull before it waits for the patroller to come into shot)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 49, 'move', 0, 4002.02, -3595.45, 129.484, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 50, 'rest', 0, 4002.02, -3595.45, 129.484, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 51, 'move', 0, 4002.02, -3595.45, 129.484, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 52, 'pull', 0, 3999.67, -3617.45, 129.101, 3, 0, 12, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10463', 'pull group 8, the patrol banshee 20054252 (path 800542520): stand pull from 4002.0 -3595.5 (22.1 yd), shot only within 3 yd of its node 3 (stratud-r14b: the old stand 3993.2 -3602.7 was 16.1 yd off it and wiped twice)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 52, 0, 10463, 4001.46, -3630.33, 130.046, 'patrol', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 53, 'wait_clear', 0, 4002.02, -3595.45, 129.484, 8, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 120, '', 'wait for the patroller 20054252 (path 800542520): holds while its fight is within 8 yd of the stand, up to 120 s (the stand pull before it waits for the patroller to come into shot)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 54, 'rest', 0, 3994.24, -3598.02, 128.735, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 55, 'move', 0, 3994.24, -3598.02, 128.735, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 56, 'pull', 0, 3980.43, -3623.11, 130.01, 9.6, 0, 22, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10412,10407,10405', 'pull group 9 and the wandering crawler 20053903 before group 6: stand pull from C4 (27.3-32.8 yd, 30.4 yd from group 6; stratud-r16a/c step 323: group 9 came into group 6''s fight, its ghoul killed the tank)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 56, 0, 10407, 3979.07, -3620.75, 129.757, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 56, 1, 10405, 3973.07, -3623.11, 130.109, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 56, 2, 10412, 3989.16, -3625.46, 130.152, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 57, 'rest', 0, 4002.02, -3595.45, 129.484, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 58, 'move', 0, 4002.02, -3595.45, 129.484, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 59, 'pull', 0, 4022.6, -3617.64, 131.35, 5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10400,10398', 'pull group 6 after group 9: stand pull from 4002.0 -3595.5 (26.0-34.6 yd), 18.8 yd from Maleki''s adds (stratud-r16c step 323: with group 9 alive the fight drew group 9, the adds and Maleki: 4 deaths)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 59, 0, 10400, 4023.59, -3616.79, 131.632, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 59, 1, 10398, 4021.41, -3618.52, 131.038, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 59, 2, 10400, 4019.96, -3614.27, 131.606, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 59, 3, 10398, 4025.44, -3620.96, 131.121, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 60, 'rest', 0, 4002.02, -3595.45, 129.484, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 64, 0, '', 'rest after group 6 to the ordinary lines at its stand, 44 yd from group 7 (stratud-r16c step 329: the full rest capped at 60 s at 100/76/100 % and paused; the full rest follows)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 61, 'move', 0, 3999.67, -3617.45, 129.101, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 62, 'rest', 0, 3999.67, -3617.45, 129.101, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 63, 'move', 0, 3999.67, -3617.45, 129.101, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 64, 'pull', 0, 4001.6, -3640.67, 131.84, 5, 0, 22, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10400,10398', 'pull group 7: stand pull from the banshee''s node 3999.67 -3617.45 (22.2-25.1 yd), 37 yd from Maleki''s adds, 29 yd from group 10''s banshee 20054242 wander'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 64, 0, 10398, 3999.92, -3639.64, 131.909, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 64, 1, 10398, 4000.77, -3642.53, 131.913, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 64, 2, 10400, 4004.1, -3639.83, 131.702, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 65, 'move', 0, 3997, -3631, 130.973, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 64, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 66, 'pull', 0, 3974.18, -3645.93, 133.51, 6.2, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 16785408, 0, '10463,10406,10405', 'Group 10. Shoot the near banshee from the east without chasing into group 11.'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 66, 0, 10406, 3975.15, -3648.3, 133.832, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 66, 1, 10405, 3972.59, -3649, 134.522, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 66, 2, 10463, 3974.81, -3640.5, 132.177, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 67, 'pull', 0, 3949.78, -3641.36, 135.65, 8.2, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '10408,10406,10407', 'pull group 11'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 67, 0, 10407, 3949.97, -3636, 134.591, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 67, 1, 10406, 3951.68, -3648.49, 136.914, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 67, 2, 10407, 3942.94, -3638.15, 136.92, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 68, 'move', 0, 3986, -3632, 130.915, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 64, 0, '', 'Return east of the crate after group 11.'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 69, 'move', 0, 3984.25, -3613.05, 129.351, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 70, 'pull', 0, 3988.89, -3541.87, 124.69, 5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '10400', 'pull group 13'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 70, 0, 10400, 3988.43, -3540.57, 124.662, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 70, 1, 10400, 3992.31, -3541.65, 124.509, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 71, 'move', 0, 3953, -3549, 128.8, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'Barthilas: walk up to him (he cannot be attacked until a member is within 10 yd)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 72, 'boss', 10435, 3959, -3550, 129, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'Barthilas down (moved from seq 5)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 73, 'move', 0, 3995, -3550, 124.44, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 64, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 74, 'pull', 0, 4014.25, -3540.64, 122.87, 5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 16785408, 0, '10464', 'Group 14. Shoot the banshee before entering the Ravener pack.'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 74, 0, 10464, 4014.25, -3540.64, 122.87, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 75, 'pull', 0, 4022.35, -3558.36, 126.13, 5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '10406,10405', 'pull group 15'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 75, 0, 10406, 4020.85, -3556.55, 125.597, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 75, 1, 10405, 4019.97, -3561.34, 126.63, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 75, 2, 10406, 4026.23, -3557.18, 126.157, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 76, 'pull', 0, 4017.73, -3520.39, 122.1, 7.7, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '10405,10407', 'pull group 16'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 76, 0, 10407, 4019.1, -3522.99, 122.102, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 76, 1, 10405, 4016.6, -3516.25, 122.13, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 76, 2, 10405, 4022.91, -3517.33, 122.107, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 76, 3, 10405, 4012.3, -3524.99, 122.062, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 77, 'pull', 0, 4056.42, -3516.3, 122.23, 5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '10405,10406', 'pull group 18'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 77, 0, 10406, 4058.27, -3517.76, 122.389, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 77, 1, 10405, 4054.57, -3514.83, 122.07, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 78, 'move', 0, 4041.27, -3535.73, 123.895, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 79, 'move', 0, 4029, -3544.27, 124.127, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 80, 'move', 0, 4008.73, -3573.87, 128.631, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 81, 'move', 0, 4006.07, -3584, 129.563, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 82, 'move', 0, 4012.7, -3610.22, 130.886, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 83, 'move', 0, 4034.12, -3645.88, 135.674, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 84, 'boss', 10438, 4035.81, -3647.78, 135.738, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 262144, 0, '10398,10400', 'boss'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 84, 0, 10438, 4035.81, -3647.78, 135.738, 'boss', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 84, 1, 10398, 4029.56, -3639.27, 133.738, 'first', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 84, 2, 10400, 4027.78, -3641.1, 133.629, 'first', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 85, 'wait_object', 175381, 4038.13, -3649.91, 135.658, 40, 0, 1, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 120, '', 'Wait for the scripted door to open'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 2, 86, 'pull', 0, 4059.17, -3668.05, 133.34, 8.9, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '10399', 'pull group 21'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 86, 0, 10399, 4057.55, -3666.56, 135.737, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 86, 1, 10399, 4065.72, -3665.17, 132.738, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 86, 2, 10399, 4057.06, -3674.9, 132.738, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 86, 3, 10399, 4063.17, -3660.81, 132.738, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 2, 86, 4, 10399, 4052.36, -3672.82, 132.738, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;

-- Leg 3
DELETE FROM `ai_dungeon_step_unit` WHERE @g_stratholme_undead = 1 AND `plan` = 'stratholme_undead' AND `leg` = 3;
DELETE FROM `ai_dungeon_step` WHERE @g_stratholme_undead = 1 AND `plan` = 'stratholme_undead' AND `leg` = 3;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 3, 0, 'move', 0, 4028.07, -3644, 135.192, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 3, 1, 'move', 0, 4019.48, -3645.59, 131.516, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 3, 2, 'move', 0, 4009.44, -3638.58, 130.774, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 3, 3, 'move', 0, 3977, -3640.53, 132.198, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 3, 4, 'rest', 0, 3977, -3640.53, 132.198, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 3, 5, 'move', 0, 3977, -3640.53, 132.198, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 3, 6, 'pull', 0, 3955.46, -3644, 134.226, 5, 0, 12, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10408,10409', 'patrol gargoyle 20053793 (path 800537930): stand pull from 3977.0 -3640.5, shot within 5 yd of its east end node (21.8 yd), before the walk west (stratud-r13a steps 344-345: the walk crossed its lane 0.5-4.1 yd off, 7 deaths)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 3, 6, 0, 10408, 3954.53, -3642.82, 134.184, 'patrol', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 3, 6, 1, 10409, 3954.53, -3642.82, 134.184, 'patrol', 'pool stand-in 25215172 for the gargoyle'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 3, 7, 'wait_clear', 0, 3977, -3640.53, 132.198, 8, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 166, '', 'wait for the patroller 20053793 (path 800537930): holds while its fight is within 8 yd of the stand, up to 166 s (the stand pull before it waits for the patroller to come into shot)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 3, 8, 'move', 0, 3948.61, -3644.43, 137.057, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 3, 9, 'move', 0, 3945.52, -3645.23, 137.746, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 3, 10, 'move', 0, 3942.94, -3638.15, 136.92, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 3, 11, 'move', 0, 3924.89, -3662.17, 139.679, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 3, 12, 'rest', 0, 3924.89, -3662.17, 139.679, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 3, 13, 'move', 0, 3924.89, -3662.17, 139.679, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 3, 14, 'pull', 0, 3898.52, -3665.43, 140.33, 5.1, 0, 22, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10400,10405', 'pull group 0 (22.1-30.7 yd): stand pull from 3924.9 -3662.2 (the gargoyle 20053793 dead)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 3, 14, 0, 10405, 3898.28, -3666.94, 140.008, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 3, 14, 1, 10400, 3894.39, -3665.17, 141.097, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 3, 14, 2, 10400, 3902.89, -3664.17, 139.883, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 3, 15, 'pull', 0, 3893.2, -3682.22, 142.12, 8.2, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '10406,10407,10412', 'pull group 1'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 3, 15, 0, 10406, 3891.44, -3678.44, 141.57, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 3, 15, 1, 10406, 3898.46, -3683.88, 142.262, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 3, 15, 2, 10407, 3891.4, -3689, 143.387, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 3, 15, 3, 10412, 3887.16, -3677.5, 141.664, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 3, 16, 'pull', 0, 3867.81, -3683.01, 142.6, 7.5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '10464,10412', 'pull group 2'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 3, 16, 0, 10412, 3861.68, -3686.35, 142.462, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 3, 16, 1, 10464, 3873.95, -3679.66, 142.745, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 3, 17, 'pull', 0, 3875.71, -3701.37, 142.76, 5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '10463', 'pull group 3'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 3, 17, 0, 10463, 3875.71, -3701.37, 142.759, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 3, 18, 'pull', 0, 3887.78, -3709.84, 143.55, 5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '10400,10398', 'pull group 4'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 3, 18, 0, 10398, 3888.94, -3708.61, 143.682, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 3, 18, 1, 10400, 3886.05, -3708.18, 143.614, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 3, 18, 2, 10400, 3888.36, -3712.72, 143.354, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 3, 19, 'move', 0, 3904, -3672.33, 139.374, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path north-east, away from Baroness Anastari 10436 (the old approach 3867 -3701.5 stood 18.4 yd from her: stratud-full1b steps 360-361 pulled her)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 3, 20, 'move', 0, 3876, -3672, 143.2, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 3, 21, 'rest', 0, 3876, -3672, 143.2, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 3, 22, 'move', 0, 3876, -3672, 143.2, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand (48 yd from Baroness Anastari; group 7''s 10405 21.8 yd off; group 5 37 yd)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 3, 23, 'pull', 0, 3846.54, -3666.64, 144.45, 13.6, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10463,10413,10406,10405', 'pull group 7: stand pull from 3876 -3672 (21.8-38.1 yd), first of the yard so no walk passes the Baroness (stratud-full1b step 361: the walk to group 5 passed 16 yd from her)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 3, 23, 0, 10413, 3840.02, -3664.83, 144.508, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 3, 23, 1, 10406, 3852.41, -3660.46, 144.55, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 3, 23, 2, 10405, 3855.54, -3664.61, 144.512, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 3, 23, 3, 10463, 3838.19, -3676.66, 144.238, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 3, 24, 'move', 0, 3842, -3671, 144.4, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 3, 25, 'rest', 0, 3842, -3671, 144.4, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 3, 26, 'move', 0, 3842, -3671, 144.4, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand (group 7''s spot, 46.7 yd from Baroness Anastari; group 5 21.4-30.0 yd, group 6 21.8-25.0 yd)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 3, 27, 'pull', 0, 3835.8, -3695.67, 143.08, 10, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10463,10400,10398', 'pull group 5 (the banshee 20054276 and the shadowcaster 20053243''s formation): stand pull from 3842 -3671 so the fight comes north, 47 yd from the Baroness, not at her stairs'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 3, 27, 0, 10400, 3835.26, -3698.04, 142.876, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 3, 27, 1, 10400, 3833.74, -3694.12, 143.266, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 3, 27, 2, 10398, 3829.61, -3698.28, 143.387, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 3, 27, 3, 10463, 3844.6, -3692.23, 142.778, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 3, 28, 'move', 0, 3842, -3671, 144.4, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand (group 6 21.8-25.0 yd)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 3, 29, 'pull', 0, 3822.39, -3683.73, 144.96, 5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10406,10405', 'pull group 6 (formation 20053654): stand pull from 3842 -3671, 21.8-25.0 yd after group 5 (its old plain walk passed 11 yd from group 5)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 3, 29, 0, 10406, 3823.46, -3682.39, 145.028, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 3, 29, 1, 10405, 3821.31, -3685.07, 144.894, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 3, 30, 'move', 0, 3807.68, -3650.65, 147.2, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'Walk through the spot of the pack the approach now clears (r47)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 3, 31, 'move', 0, 3815.46, -3650.95, 146.751, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 3, 32, 'move', 0, 3832.25, -3675.19, 145.232, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 3, 33, 'wait_clear', 0, 3832.25, -3675.19, 145.232, 20, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 90, '', 'hold 46.7 yd from Baroness Anastari 10436 until no hostile is within 20 yd (stratud-r12a/b: the old approach 3849 -3699.5 / 3855 -3713.1, 17.4 / 2.6 yd from her, fought her before her boss row)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 3, 34, 'rest', 0, 3832.25, -3675.19, 145.232, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'rest to the full lines 46.7 yd from Baroness Anastari 10436; her boss row walks in from here'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 3, 35, 'boss', 10436, 3855.34, -3715.75, 148.175, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 262144, 0, '', 'boss'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 3, 35, 0, 10436, 3855.34, -3715.75, 148.175, 'boss', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 3, 36, 'wait_object', 175380, 3853.47, -3722.94, 148.094, 40, 0, 1, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 120, '', 'Wait for the scripted door to open'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 3, 37, 'pull', 0, 3847.35, -3750.09, 145.77, 8.8, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '10399', 'pull group 12'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 3, 37, 0, 10399, 3848.18, -3747.74, 148.174, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 3, 37, 1, 10399, 3852.87, -3754.37, 145.175, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 3, 37, 2, 10399, 3840.35, -3751.6, 145.175, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 3, 37, 3, 10399, 3855.6, -3749.94, 145.175, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 3, 37, 4, 10399, 3839.77, -3746.79, 145.175, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;

-- Leg 4
DELETE FROM `ai_dungeon_step_unit` WHERE @g_stratholme_undead = 1 AND `plan` = 'stratholme_undead' AND `leg` = 4;
DELETE FROM `ai_dungeon_step` WHERE @g_stratholme_undead = 1 AND `plan` = 'stratholme_undead' AND `leg` = 4;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 4, 0, 'hold', 6, 3861.33, -3714.47, 149.291, 0, 0, 3, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8, 120, '', 'All three ziggurat crystals must be dead'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 4, 1, 'move', 0, 3861.33, -3714.47, 149.291, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 4, 2, 'move', 0, 3865.07, -3705.87, 142.649, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 4, 3, 'move', 0, 3904, -3672.33, 139.374, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 4, 4, 'move', 0, 3921.95, -3665.71, 138.894, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 4, 5, 'move', 0, 3956.99, -3639.57, 133.652, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 4, 6, 'move', 0, 3978.4, -3623, 130.112, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 4, 7, 'move', 0, 3984.25, -3613.05, 129.351, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 4, 8, 'move', 0, 3983.13, -3577.07, 127.174, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 4, 9, 'move', 0, 3983.93, -3575.09, 128.669, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 4, 10, 'move', 0, 3989.33, -3570.4, 128.474, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 4, 11, 'move', 0, 4027.36, -3511.01, 122.808, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 4, 12, 'move', 0, 4033.17, -3506.85, 122.032, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 4, 13, 'move', 0, 4036, -3484.5, 121.8, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 64, 0, '', 'Gather at the courtyard firing point before the pull.'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 4, 14, 'rest', 0, 4036, -3484.5, 121.8, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'Rest to full on the defended spot.'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 4, 15, 'move', 0, 4031.77, -3464.05, 122.336, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 64, 0, '', 'Confirm the same exact stand before the tank shot.'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 4, 16, 'pull', 0, 4040.22, -3443.81, 119.75, 12, 0, 0, 0, 0, 0, 0, 0, NULL, 4, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 83927040, 0, '10697,10416,10417', 'Shoot Belcher 20054040 and defend here. Focus engaged slimes then Spewers then Belchers. No walk fallback.'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 4, 16, 0, 10417, 4040.22, -3443.81, 119.751, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 4, 17, 'rest', 0, 4036, -3484.5, 121.8, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'Rest here after the opener before receiving the remaining waves.'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 4, 18, 'hold', 8, 4036, -3484.5, 121.8, 14, 0, 3, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8, 900, '10416,10417,10697', 'Defend the firing point until Ramstein spawns (instance data 8 reaches DONE).'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 4, 19, 'rest', 0, 4031.77, -3464.05, 122.336, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'Ramstein: rest to full at the courtyard mouth; he is fought here'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 4, 20, 'move', 0, 4005.6, -3392.5, 116.5, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 64, 0, '', 'Ramstein fought and held at the rest point'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 4, 22, 'hold', 4, 4005.6, -3392.5, 116.5, 65, 0, 3, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 2097160, 180, '10439', 'Ramstein fought and held at the rest point'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 4, 23, 'rest', 0, 4005.6, -3392.5, 116.5, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'Rest away from the Black Guard home (part A, priest-waves-1225)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 4, 24, 'wait_object', 175796, 4032.69, -3364.54, 115.054, 40, 0, 1, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 120, '', 'Black Guards are out when this door opens; the party stays at the mouth'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 4, 25, 'rest', 0, 4005.6, -3392.5, 116.5, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048640, 0, '', 'Rest away from the Black Guard home (part A, priest-waves-1225)'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 4, 26, 'move', 0, 4040.22, -3443.81, 119.75, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 64, 0, '', 'Black Guard shot stand, 25 yd from their end point'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 4, 27, 'pull', 0, 4033.34, -3402, 117, 30, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 67117056, 0, '10394', 'Black Guard Sentries (summoned, no unit row): stand pull, fight at the mouth'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 4, 28, 'pull', 0, 4097.98, -3397.96, 115.99, 18, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '10416', 'pull group 10'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 4, 28, 0, 10416, 4097.98, -3397.96, 115.993, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 4, 29, 'pull', 0, 4089.61, -3431.32, 116.94, 18, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '10417', 'pull group 11'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 4, 29, 0, 10417, 4089.61, -3431.32, 116.945, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 4, 30, 'move', 0, 4032, -3413.33, 115.974, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 4, 31, 'pull', 0, 3990.78, -3381.93, 118.72, 18, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '10416', 'pull group 12'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 4, 31, 0, 10416, 3990.78, -3381.93, 118.724, 'pack', ''
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 4, 32, 'boss', 10439, 4033.01, -3404.33, 115.355, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 262144, 180, '', 'Ramstein the Gorger'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 4, 33, 'hold', 175796, 4032.69, -3364.54, 115.054, 40, 0, 1, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 16, 180, '', 'Wait for the delayed Black Guard release to open the inner door'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 4, 34, 'pull', 0, 3995.31, -3425.23, 120.99, 90, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '11030,10394', 'Pull surviving released waves'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 4, 35, 'wait_clear', 0, 3995.31, -3425.23, 120.99, 90, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 180, '', 'Require the released wave area clear, including on resume'
FROM DUAL WHERE @g_stratholme_undead = 1;

-- Leg 5
DELETE FROM `ai_dungeon_step_unit` WHERE @g_stratholme_undead = 1 AND `plan` = 'stratholme_undead' AND `leg` = 5;
DELETE FROM `ai_dungeon_step` WHERE @g_stratholme_undead = 1 AND `plan` = 'stratholme_undead' AND `leg` = 5;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 5, 0, 'move', 0, 4033.53, -3398.67, 116.633, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 5, 1, 'move', 0, 4032.47, -3392, 119.774, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 5, 2, 'move', 0, 4031.67, -3382.67, 119.774, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 5, 3, 'move', 0, 4040.61, -3378.77, 118.932, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 5, 4, 'move', 0, 4042.24, -3374.75, 117.78, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 5, 5, 'move', 0, 4031.7, -3374, 117.6, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 5, 6, 'move', 0, 4017, -3357, 115.07, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'to'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_undead', 5, 7, 'boss', 10440, 4035.83, -3336.31, 115.144, 0, 0, 0, 175796, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 262144, 0, '', 'boss'
FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_undead', 5, 7, 0, 10440, 4035.83, -3336.31, 115.144, 'boss', ''
FROM DUAL WHERE @g_stratholme_undead = 1;

-- The locked gates: the Key to the City or Lockpicking 300 opens them.
INSERT INTO `ai_dungeon_leg_need` (`plan`,`leg`,`item`,`mode`,`pick`,`object`,`name`,`how`,`comment`) SELECT 'stratholme_undead', 0, 12382, 2, 300, 175368, 'Key to the City', 'Stratholme: Magistrate Barthilas (100 %) | doors: 175352, 175353', 'Service Entrance Gate and King''s Square Gates' FROM DUAL WHERE @g_stratholme_undead = 1;
INSERT INTO `ai_dungeon_leg_need` (`plan`,`leg`,`item`,`mode`,`pick`,`object`,`name`,`how`,`comment`) SELECT 'stratholme_undead', 1, 12382, 2, 300, 175352, 'Key to the City', 'Stratholme: Magistrate Barthilas (100 %) | doors: 175353, 175357, 175356', 'King''s Square Gates again, then the Gauntlet Gates' FROM DUAL WHERE @g_stratholme_undead = 1;

COMMIT;
