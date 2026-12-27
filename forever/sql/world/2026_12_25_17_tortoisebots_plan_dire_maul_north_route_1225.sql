-- dire_maul_north: map 429, 5 legs, 196 steps, 75 pull groups, 235 unit rows
-- Route played to the final boss on core 0.1.44.
-- Leg 2 seq 17 waits for the Eyes to clear and keeps only the two warlocks as pull units.
-- Leg 4 gives three wanderers their own pull and carries the later units forward with their steps.

START TRANSACTION;
SET @g_dmnroute := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`, QUOTE(`kind`), `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`radius` * 1000 + 0.5) AS SIGNED), `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, QUOTE(`ledge`), IFNULL(CAST(FLOOR(`stand_leash_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(CAST(FLOOR(`step_off_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(`patrol_wait_s`, 'N'), IFNULL(CAST(FLOOR(`patrol_clear_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(`pull_no_healer`, 'N'), IFNULL(`rest_hp_pct`, 'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_north') = '195:418699801909';
SET @g_dmnroute := @g_dmnroute = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`, `idx`, `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step_unit` WHERE `plan` = 'dire_maul_north') = '236:525547321415';
INSERT INTO `ai_route_skip` (`file`, `map`, `skipped`) SELECT '2026_12_25_17_tortoisebots_plan_dire_maul_north_route_1225.sql', 429, @g_dmnroute = 0 FROM DUAL ON DUPLICATE KEY UPDATE `skipped` = LEAST(`skipped`, @g_dmnroute = 0);
SELECT @g_dmnroute AS guard_expect_1;

DELETE FROM `ai_dungeon_step_unit`
WHERE @g_dmnroute = 1 AND `plan` = 'dire_maul_north' AND `leg` = 2 AND `seq` = 17;
DELETE FROM `ai_dungeon_step`
WHERE @g_dmnroute = 1 AND `plan` = 'dire_maul_north' AND `leg` = 2 AND `seq` = 17;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `radius`, `param`, `patrol_wait_s`, `patrol_clear_yd`, `rest_hp_pct`, `rest_mana_pct`, `flags`, `entries`, `comment`) SELECT
  'dire_maul_north',2,17,'pull',482.4,603.94,-25.32,5.14,30,400,50,95,95,8192,'11448','pull group 9; stand pull from seq 16'
FROM DUAL WHERE @g_dmnroute = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'dire_maul_north', 2, 17, 0, 11448, 480.812, 600.12, -25.32, 'pack', ''
FROM DUAL WHERE @g_dmnroute = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'dire_maul_north', 2, 17, 1, 11448, 483.991, 607.756, -25.321, 'pack', ''
FROM DUAL WHERE @g_dmnroute = 1;

DELETE FROM `ai_dungeon_step_unit`
WHERE @g_dmnroute = 1 AND `plan` = 'dire_maul_north' AND `leg` = 4 AND `seq` >= 1;
DELETE FROM `ai_dungeon_step`
WHERE @g_dmnroute = 1 AND `plan` = 'dire_maul_north' AND `leg` = 4 AND `seq` >= 1;
INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`radius`,`patrol_wait_s`,`entries`,`comment`)
SELECT
  'dire_maul_north', 4, 1, 'pull', 0, 679.89, 458.83, 29.49, 19.02, NULL, '11445', 'pull group 0'
FROM DUAL WHERE @g_dmnroute = 1;
INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`radius`,`patrol_wait_s`,`entries`,`comment`)
SELECT
  'dire_maul_north', 4, 2, 'pull', 0, 684.255, 457.807, 29.46, 20, 259, '13036', 'wanderers-1225 own pull 13036'
FROM DUAL WHERE @g_dmnroute = 1;
INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`radius`,`patrol_wait_s`,`entries`,`comment`)
SELECT
  'dire_maul_north', 4, 3, 'pull', 0, 687.23, 507.2, 29.12, 7.87, NULL, '11445,11444', 'pull group 1'
FROM DUAL WHERE @g_dmnroute = 1;
INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`radius`,`patrol_wait_s`,`entries`,`comment`)
SELECT
  'dire_maul_north', 4, 4, 'pull', 0, 711.22, 480.7, 28.18, 20.54, NULL, '13036', 'pull group 2'
FROM DUAL WHERE @g_dmnroute = 1;
INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`radius`,`patrol_wait_s`,`entries`,`comment`)
SELECT
  'dire_maul_north', 4, 5, 'pull', 0, 736.71, 430.79, 28.24, 9.55, NULL, '11444,11445', 'pull group 3'
FROM DUAL WHERE @g_dmnroute = 1;
INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`radius`,`patrol_wait_s`,`entries`,`comment`)
SELECT
  'dire_maul_north', 4, 6, 'move', 0, 761.809, 474.034, 28.305, 0, NULL, '', 'approach path'
FROM DUAL WHERE @g_dmnroute = 1;
INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`radius`,`patrol_wait_s`,`entries`,`comment`)
SELECT
  'dire_maul_north', 4, 7, 'move', 0, 761.867, 474.133, 28.305, 0, NULL, '', 'approach path'
FROM DUAL WHERE @g_dmnroute = 1;
INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`radius`,`patrol_wait_s`,`entries`,`comment`)
SELECT
  'dire_maul_north', 4, 8, 'move', 0, 800.13, 478.19, 37.51, 0, NULL, '', 'approach path'
FROM DUAL WHERE @g_dmnroute = 1;
INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`radius`,`patrol_wait_s`,`entries`,`comment`)
SELECT
  'dire_maul_north', 4, 9, 'boss', 11501, 829.697, 481.328, 37.401, 0, NULL, '14324', 'boss'
FROM DUAL WHERE @g_dmnroute = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'dire_maul_north', 4, 1, 0, 11445, 667.484, 467.305, 29.539, 'pack', ''
FROM DUAL WHERE @g_dmnroute = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'dire_maul_north', 4, 1, 1, 11445, 676.629, 460.347, 29.541, 'pack', ''
FROM DUAL WHERE @g_dmnroute = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'dire_maul_north', 4, 1, 2, 11445, 682.913, 465.75, 29.462, 'patrol', ''
FROM DUAL WHERE @g_dmnroute = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'dire_maul_north', 4, 2, 0, 13036, 682.682, 454.001, 29.46, 'pack', ''
FROM DUAL WHERE @g_dmnroute = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'dire_maul_north', 4, 2, 1, 13036, 684.255, 457.807, 29.46, 'pack', ''
FROM DUAL WHERE @g_dmnroute = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'dire_maul_north', 4, 2, 2, 13036, 688.389, 454.676, 29.466, 'pack', ''
FROM DUAL WHERE @g_dmnroute = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'dire_maul_north', 4, 3, 0, 11445, 692.195, 511.417, 28.259, 'pack', ''
FROM DUAL WHERE @g_dmnroute = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'dire_maul_north', 4, 3, 1, 11444, 688.46, 505.916, 29.553, 'pack', ''
FROM DUAL WHERE @g_dmnroute = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'dire_maul_north', 4, 3, 2, 11445, 681.03, 504.275, 29.544, 'pack', ''
FROM DUAL WHERE @g_dmnroute = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'dire_maul_north', 4, 4, 0, 13036, 714.798, 484.467, 28.178, 'pack', ''
FROM DUAL WHERE @g_dmnroute = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'dire_maul_north', 4, 4, 1, 13036, 707.292, 490.773, 28.178, 'pack', ''
FROM DUAL WHERE @g_dmnroute = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'dire_maul_north', 4, 4, 2, 13036, 714.151, 496.977, 28.179, 'pack', ''
FROM DUAL WHERE @g_dmnroute = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'dire_maul_north', 4, 4, 3, 13036, 715.05, 466.379, 28.178, 'pack', ''
FROM DUAL WHERE @g_dmnroute = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'dire_maul_north', 4, 4, 4, 13036, 709.838, 476.941, 28.178, 'pack', ''
FROM DUAL WHERE @g_dmnroute = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'dire_maul_north', 4, 4, 5, 13036, 706.174, 468.68, 28.178, 'pack', ''
FROM DUAL WHERE @g_dmnroute = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'dire_maul_north', 4, 5, 0, 11444, 735.327, 423.83, 28.263, 'pack', ''
FROM DUAL WHERE @g_dmnroute = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'dire_maul_north', 4, 5, 1, 11445, 743.179, 436.379, 28.266, 'pack', ''
FROM DUAL WHERE @g_dmnroute = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'dire_maul_north', 4, 5, 2, 11445, 731.622, 432.155, 28.178, 'pack', ''
FROM DUAL WHERE @g_dmnroute = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'dire_maul_north', 4, 9, 0, 11501, 829.697, 481.328, 37.401, 'boss', ''
FROM DUAL WHERE @g_dmnroute = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'dire_maul_north', 4, 9, 1, 14324, 833.995, 489.543, 37.401, 'first', ''
FROM DUAL WHERE @g_dmnroute = 1;

COMMIT;
