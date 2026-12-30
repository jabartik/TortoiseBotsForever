-- kroldok_stronghold: map 3039, 6 legs, 148 steps, 69 pull groups, 192 unit rows
-- The lower pens and tower pulls come before crossing the boss patrol lanes.
-- Both locked gates are off the boss route and open on encounter completion.
-- The final two guards stand within 7 yards of the boss. A single fight keeps the full rest and guard priority.
START TRANSACTION;
SET @g_kroldok_0145 := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`,
  QUOTE(`kind`), `entry`, HEX(ST_AsWKB(POINT(`x`, 0))), HEX(ST_AsWKB(POINT(`y`, 0))), HEX(ST_AsWKB(POINT(`z`, 0))),
  HEX(ST_AsWKB(POINT(`radius`, 0))), `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`,
  QUOTE(`ledge`), IFNULL(HEX(ST_AsWKB(POINT(`stand_leash_yd`, 0))), 'N'), IFNULL(HEX(ST_AsWKB(POINT(`step_off_yd`, 0))),
  'N'), IFNULL(`patrol_wait_s`, 'N'), IFNULL(HEX(ST_AsWKB(POINT(`patrol_clear_yd`, 0))), 'N'), IFNULL(`pull_no_healer`,
  'N'), IFNULL(`rest_hp_pct`, 'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`),
  QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step`
  WHERE `plan` = 'kroldok_stronghold') IN ('134:269588076070');
SET @g_kroldok_0145 := @g_kroldok_0145 = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, `seq`, `idx`, `entry`, HEX(ST_AsWKB(POINT(`x`, 0))), HEX(ST_AsWKB(POINT(`y`, 0))),
  HEX(ST_AsWKB(POINT(`z`, 0))), QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'kroldok_stronghold') IN ('146:318411658808');
INSERT INTO `ai_route_skip` (`file`, `map`, `skipped`) SELECT
  '2026_12_30_04_tortoisebots_plan_kroldok_stronghold_core_0145.sql', 3039, @g_kroldok_0145 = 0 FROM DUAL ON DUPLICATE
  KEY UPDATE `skipped` = LEAST(`skipped`, @g_kroldok_0145 = 0);
SELECT @g_kroldok_0145 AS guard_expect_1;

-- Leg 0
DELETE FROM `ai_dungeon_step_unit`
  WHERE @g_kroldok_0145 = 1 AND `plan` = 'kroldok_stronghold' AND `leg` = 0
  AND `seq` IN (1,2,3,4,6,7,8,9,10,11,12,13,14,15,16,17);
DELETE FROM `ai_dungeon_step`
  WHERE @g_kroldok_0145 = 1 AND `plan` = 'kroldok_stronghold' AND `leg` = 0
  AND `seq` IN (1,2,3,4,7,8,9,10,11,12,13,14,15,16,17);
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 0, 1, 'pull', 0, -7553.436, -3773.903, 132.259, 12.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '258687', 'patrol on the entry ramp'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 0, 2, 'pull', 0, -7548.24, -3794.47, 128.17, 12.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '258687', 'ramp guard and the patrol below it'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 0, 3, 'pull', 0, -7533.14, -3791.99, 131.46, 10.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '257900', 'pull group 2'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 0, 4, 'pull', 0, -7521.15, -3754.0, 141.75, 10.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '258687', 'pull group 3'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 0, 7, 'pull', 0, -7567.757, -3789.993, 125.698, 16.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '258687', 'brute on the lower entry lane'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 0, 8, 'pull', 0, -7564.83, -3820.76, 124.85, 10.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '257900', 'pull group 5'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 0, 9, 'move', 0, -7564.83, -3820.76, 124.85, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'stand on the lower patrol lane after clearing the west pen'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 0, 10, 'boss', 258966, -7583.903, -3842.708, 136.308, 34.0, 0, 0, 0, 0, 0, 0, 0, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '257900', 'boss'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 0, 11, 'pull', 0, -7551.42, -3849.75, 130.22, 15.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '258687,257900', 'pull group 6'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 0, 12, 'pull', 0, -7529.96, -3853.39, 125.57, 10.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '257900', 'pull group 7'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 0, 13, 'pull', 0, -7506.33, -3851.11, 123.98, 10.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '257900', 'pull group 8'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 0, 14, 'pull', 0, -7515.71, -3832.93, 125.99, 15.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '257900', 'two on the path and one by the pens'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 0, 15, 'pull', 0, -7512.887, -3879.258, 125.121, 10.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '257900', 'two slaves at the bend below the east ledge'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 0, 16, 'move', 0, -7488.0, -3851.2, 137.67, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'floor approach above the derived stand'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 0, 17, 'pull', 0, -7467.04, -3852.226, 135.882, 10.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '258687', 'two guards on the east ledge'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 0, 1, 0, 258687, -7553.436, -3773.903, 132.259, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 0, 2, 0, 258687, -7549.242, -3789.384, 129.328, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 0, 2, 1, 258687, -7548.412, -3787.351, 128.884, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 0, 3, 0, 257900, -7533.78, -3793.62, 131.2, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 0, 4, 0, 258687, -7518.649, -3758.403, 140.436, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 0, 4, 1, 258687, -7525.096, -3754.609, 140.189, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 0, 6, 0, 258042, -7528.663, -3729.2, 147.712, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 0, 6, 1, 258042, -7524.588, -3726.808, 147.463, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 0, 7, 0, 258687, -7603.165, -3815.781, 126.61, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 0, 8, 0, 257900, -7564.95, -3822.5, 124.8, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 0, 10, 0, 258966, -7583.903, -3842.708, 136.308, 'boss', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 0, 10, 1, 257900, -7582.624, -3837.97, 126.72, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 0, 10, 2, 257900, -7584.74, -3834.693, 126.719, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 0, 11, 0, 258687, -7554.96, -3847.35, 129.64, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 0, 11, 1, 257900, -7545.569, -3858.728, 131.08, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 0, 11, 2, 257900, -7548.774, -3858.228, 131.08, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 0, 12, 0, 257900, -7528.944, -3857.592, 125.556, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 0, 13, 0, 257900, -7505.702, -3849.568, 123.894, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 0, 14, 0, 257900, -7513.705, -3838.356, 126.597, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 0, 14, 1, 257900, -7513.884, -3827.945, 125.595, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 0, 14, 2, 257900, -7514.434, -3823.253, 124.798, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 0, 15, 0, 257900, -7515.847, -3876.899, 125.023, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 0, 15, 1, 257900, -7509.927, -3881.618, 125.219, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 0, 17, 0, 258687, -7470.946, -3850.566, 136.214, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 0, 17, 1, 258687, -7463.134, -3853.887, 135.549, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

-- Leg 1
DELETE FROM `ai_dungeon_step_unit`
  WHERE @g_kroldok_0145 = 1 AND `plan` = 'kroldok_stronghold' AND `leg` = 1
  AND `seq` IN (1,2,3,4,5,6,7,8,9,10);
DELETE FROM `ai_dungeon_step`
  WHERE @g_kroldok_0145 = 1 AND `plan` = 'kroldok_stronghold' AND `leg` = 1
  AND `seq` IN (1,2,3,4,5,6,7,8,9);
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 1, 1, 'pull', 0, -7423.0, -4017.46, 161.83, 20.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '258042,258104,258687',
    'three guards at the landing and the brute behind them'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 1, 2, 'pull', 0, -7496.891, -4063.252, 150.937, 24.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '258042,258104', 'gate rank and the crossing patrol'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 1, 3, 'pull', 0, -7516.948, -4065.649, 150.832, 18.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '258042', 'north rank behind the crossing patrol'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 1, 4, 'pull', 0, -7483.994, -4092.051, 152.615, 10.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '258042,258104', 'three guards at the south wall'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 1, 5, 'move', 0, -7489.9, -4093.1, 152.45, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'stand on the cleared south wall before shooting into the tower'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 1, 6, 'pull', 0, -7515.561, -4087.806, 150.915, 13.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '258042',
    'clear the near side from the south wall before crossing the boss lane'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 1, 7, 'boss', 258972, -7529.69, -4079.151, 151.447, 36.0, 0, 0, 0, 0, 0, 0, 0, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '258042', 'boss'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 1, 8, 'pull', 0, -7560.93, -4209.62, 151.72, 10.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '262067', 'pull group 5'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 1, 9, 'pull', 0, -7535.84, -4227.59, 152.17, 19.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '258687,258042,258104', 'guard group at the south junction'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 1, 10, 'pull', 0, -7524.19, -4243.56, 152.53, 10.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '258687', 'pull group 7'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 1, 1, 0, 258042, -7426.64, -4016.52, 161.57, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 1, 1, 1, 258104, -7423.573, -4026.552, 160.524, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 1, 1, 2, 258042, -7418.533, -4025.491, 161.473, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 1, 1, 3, 258687, -7408.55, -4025.804, 164.504, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 1, 2, 0, 258042, -7477.384, -4061.77, 151.793, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 1, 2, 1, 258042, -7485.267, -4065.81, 151.373, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 1, 2, 2, 258042, -7496.891, -4063.252, 150.937, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 1, 2, 3, 258042, -7497.479, -4060.641, 151.162, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 1, 2, 4, 258104, -7506.311, -4065.548, 150.794, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 1, 3, 0, 258042, -7515.134, -4064.866, 150.903, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 1, 3, 1, 258042, -7516.948, -4065.649, 150.832, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 1, 3, 2, 258042, -7529.854, -4058.377, 150.932, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 1, 3, 3, 258042, -7531.509, -4057.09, 150.861, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 1, 4, 0, 258042, -7485.399, -4089.917, 152.251, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 1, 4, 1, 258042, -7481.53, -4090.903, 152.941, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 1, 4, 2, 258104, -7485.052, -4095.333, 152.652, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 1, 6, 0, 258042, -7511.478, -4080.399, 150.825, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 1, 6, 1, 258042, -7509.774, -4082.247, 151.017, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 1, 6, 2, 258042, -7520.372, -4093.125, 150.866, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 1, 6, 3, 258042, -7520.622, -4095.453, 150.95, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 1, 7, 0, 258972, -7529.69, -4079.151, 151.447, 'boss', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 1, 7, 1, 258042, -7525.042, -4081.175, 150.883, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 1, 7, 2, 258042, -7523.436, -4082.036, 150.857, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 1, 7, 3, 258042, -7537.273, -4080.158, 151.258, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 1, 7, 4, 258042, -7541.349, -4080.703, 151.19, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 1, 7, 5, 258042, -7555.024, -4085.464, 151.895, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 1, 7, 6, 258042, -7556.905, -4087.986, 152.232, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 1, 7, 7, 258042, -7556.16, -4092.478, 153.427, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 1, 8, 0, 262067, -7560.93, -4209.62, 151.72, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 1, 9, 0, 258687, -7539.61, -4226.75, 150.963, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 1, 9, 1, 258042, -7525.621, -4224.101, 152.62, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 1, 9, 2, 258104, -7523.652, -4220.278, 152.631, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 1, 9, 3, 258687, -7521.047, -4228.036, 152.651, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 1, 10, 0, 258687, -7525.997, -4244.676, 152.329, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

-- Leg 2
DELETE FROM `ai_dungeon_step_unit`
  WHERE @g_kroldok_0145 = 1 AND `plan` = 'kroldok_stronghold' AND `leg` = 2
  AND `seq` IN (1,2,3,4,5,18,20,25,27,31,32,34,37,38,39,40,41,42,43,45,46,47,48,49,50,51,53);
DELETE FROM `ai_dungeon_step`
  WHERE @g_kroldok_0145 = 1 AND `plan` = 'kroldok_stronghold' AND `leg` = 2
  AND `seq` >= 3 AND `seq` <= 46;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 3, 'pull', 0, -7372.663, -3928.041, 165.833, 15.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '258687,258042,258104',
    'road camp before the turn onto the upper path'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 4, 'pull', 0, -7352.1, -3927.23, 168.43, 13.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '258102', 'pull group 2'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 5, 'pull', 0, -7332.97, -3905.59, 169.3, 13.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '258687,258042,258104', 'pull group 3'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 6, 'move', 0, -7350.97, -3936.76, 167.96, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 2 upper route 1/31 (mesh route pull group 3 -> pull group 4 approach, 1045.9 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 7, 'move', 0, -7368.98, -3967.94, 167.13, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 2 upper route 2/31 (mesh route pull group 3 -> pull group 4 approach, 1045.9 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 8, 'move', 0, -7392.07, -3994.7, 163.99, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 2 upper route 3/31 (mesh route pull group 3 -> pull group 4 approach, 1045.9 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 9, 'move', 0, -7424.0, -4010.67, 162.37, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 2 upper route 4/31 (mesh route pull group 3 -> pull group 4 approach, 1045.9 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 10, 'move', 0, -7450.99, -4037.66, 156.91, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 2 upper route 5/31 (mesh route pull group 3 -> pull group 4 approach, 1045.9 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 11, 'move', 0, -7477.98, -4064.65, 151.99, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 2 upper route 6/31 (mesh route pull group 3 -> pull group 4 approach, 1045.9 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 12, 'move', 0, -7503.44, -4090.1, 151.97, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 2 upper route 7/31 (mesh route pull group 3 -> pull group 4 approach, 1045.9 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 13, 'move', 0, -7528.89, -4115.56, 151.52, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 2 upper route 8/31 (mesh route pull group 3 -> pull group 4 approach, 1045.9 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 14, 'move', 0, -7537.25, -4148.26, 156.67, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 2 upper route 9/31 (mesh route pull group 3 -> pull group 4 approach, 1045.9 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 15, 'move', 0, -7538.92, -4184.22, 155.93, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 2 upper route 10/31 (mesh route pull group 3 -> pull group 4 approach, 1045.9 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 16, 'move', 0, -7531.7, -4220.12, 152.25, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 2 upper route 11/31 (mesh route pull group 3 -> pull group 4 approach, 1045.9 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 17, 'move', 0, -7508.04, -4246.63, 152.82, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 2 upper route 12/31 (mesh route pull group 3 -> pull group 4 approach, 1045.9 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 18, 'pull', 0, -7481.401, -4273.42, 155.41, 16.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '258687,262067', 'two brutes and the nearby guards below the climb'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 19, 'move', 0, -7481.73, -4271.63, 156.15, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 2 upper route 13/31 (mesh route pull group 3 -> pull group 4 approach, 1045.9 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 20, 'pull', 0, -7444.898, -4294.171, 156.848, 25.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '258687,258104,258042', 'camp across the foot of the road'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 21, 'move', 0, -7453.5, -4293.97, 157.25, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 2 upper route 14/31 (mesh route pull group 3 -> pull group 4 approach, 1045.9 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 22, 'move', 0, -7424.0, -4309.33, 158.3, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 2 upper route 15/31 (mesh route pull group 3 -> pull group 4 approach, 1045.9 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 23, 'move', 0, -7391.81, -4317.92, 168.87, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 2 upper route 16/31 (mesh route pull group 3 -> pull group 4 approach, 1045.9 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 24, 'move', 0, -7357.91, -4320.22, 171.63, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 2 upper route 17/31 (mesh route pull group 3 -> pull group 4 approach, 1045.9 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 25, 'pull', 0, -7306.792, -4315.649, 175.826, 10.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '258042', 'guards on the bend above the road'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 26, 'move', 0, -7322.84, -4313.77, 174.96, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 2 upper route 18/31 (mesh route pull group 3 -> pull group 4 approach, 1045.9 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 27, 'move', 0, -7288.16, -4302.48, 179.9, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 2 upper route 19/31 (mesh route pull group 3 -> pull group 4 approach, 1045.9 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 28, 'move', 0, -7267.29, -4275.7, 188.19, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 2 upper route 20/31 (mesh route pull group 3 -> pull group 4 approach, 1045.9 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 29, 'move', 0, -7256.12, -4241.39, 196.75, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 2 upper route 21/31 (mesh route pull group 3 -> pull group 4 approach, 1045.9 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 30, 'move', 0, -7254.04, -4221.87, 201.11, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 2 upper route 22/31 (mesh route pull group 3 -> pull group 4 approach, 1045.9 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 31, 'pull', 0, -7248.8, -4193.52, 212.23, 13.9, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '258100,258038', 'cleared on the way up: leg 2 pull group 10'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 32, 'move', 0, -7253.72, -4193.87, 211.37, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 2 upper route 23/31 (mesh route pull group 3 -> pull group 4 approach, 1045.9 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 33, 'move', 0, -7253.49, -4173.87, 219.43, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 2 upper route 24/31 (mesh route pull group 3 -> pull group 4 approach, 1045.9 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 34, 'pull', 0, -7256.771, -4139.889, 236.19, 10.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '258100,258038', 'casters beside the lower ramp'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 35, 'move', 0, -7251.71, -4140.07, 234.57, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 2 upper route 25/31 (mesh route pull group 3 -> pull group 4 approach, 1045.9 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 36, 'move', 0, -7249.66, -4113.34, 243.36, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 2 upper route 26/31 (mesh route pull group 3 -> pull group 4 approach, 1045.9 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 37, 'pull', 0, -7269.961, -4076.812, 256.084, 10.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '258042', 'two guards before the upper ramp'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 38, 'pull', 0, -7243.16, -4085.18, 251.0, 19.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '258040,258100', 'guard at the lower ramp and both uphill patrols'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 39, 'move', 0, -7250.49, -4108.37, 245.94, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 2 upper route 27/31 (mesh route pull group 3 -> pull group 4 approach, 1045.9 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 40, 'move', 0, -7264.07, -4074.53, 255.21, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 2 upper route 28/31 (mesh route pull group 3 -> pull group 4 approach, 1045.9 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 41, 'pull', 0, -7285.274, -4032.654, 262.82, 10.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '258038', 'two casters on the ramp crest'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 42, 'move', 0, -7279.61, -4042.4, 261.81, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 2 upper route 29/31 (mesh route pull group 3 -> pull group 4 approach, 1045.9 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 43, 'pull', 0, -7265.034, -4020.638, 263.215, 23.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '257900', 'wanderers across the top road'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 44, 'move', 0, -7280.0, -4010.0, 263.27, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 2 upper route 30/31 (mesh route pull group 3 -> pull group 4 approach, 1045.9 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 45, 'move', 0, -7280.0, -3996.0, 263.36, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 2 upper route 31/31 (mesh route pull group 3 -> pull group 4 approach, 1045.9 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 46, 'move', 0, -7300.0, -3982.0, 263.79, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'use the existing floor point before the next fight'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 47, 'pull', 0, -7315.034, -4002.873, 264.509, 18.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '258100', 'the patrol below the upper boss'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 48, 'boss', 258964, -7319.526, -4019.04, 264.599, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '258100,258040', 'boss'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 49, 'pull', 0, -7309.99, -4058.73, 263.26, 28.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '258038,258100,257900', 'upper casters and the wandering guard'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 50, 'pull', 0, -7330.031, -4136.844, 258.28, 10.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '258040,258038',
    'caster and guard on the west edge of the upper room'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 51, 'pull', 0, -7300.261, -4165.58, 253.731, 18.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '258100,258040,258104', 'guards and the patrol on the descent'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 52, 'move', 0, -7309.471, -4232.631, 250.04, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'use the existing floor point before the next fight'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 2, 53, 'pull', 0, -7320.57, -4245.01, 245.43, 12.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '257885', 'pull group 11'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 1, 0, 258687, -7385.99, -3972.312, 166.168, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 1, 1, 258042, -7381.65, -3967.82, 166.66, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 2, 0, 258687, -7352.71, -3960.89, 168.483, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 3, 0, 258687, -7378.212, -3933.32, 165.804, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 3, 1, 258687, -7368.297, -3920.493, 165.721, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 3, 2, 258042, -7368.385, -3932.634, 165.996, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 3, 3, 258042, -7369.635, -3930.111, 165.84, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 3, 4, 258104, -7378.785, -3923.649, 165.804, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 4, 0, 258102, -7353.982, -3936.833, 167.46, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 5, 0, 258687, -7336.181, -3913.814, 168.731, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 5, 1, 258042, -7331.158, -3905.333, 168.641, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 5, 2, 258104, -7327.113, -3907.76, 168.807, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 5, 3, 258042, -7331.452, -3909.286, 168.649, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 18, 0, 258687, -7482.369, -4266.666, 156.065, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 18, 1, 258687, -7474.838, -4263.393, 156.318, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 18, 2, 262067, -7483.618, -4280.297, 154.788, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 18, 3, 262067, -7484.778, -4283.323, 154.469, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 20, 0, 258687, -7459.583, -4283.679, 156.587, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 20, 1, 258104, -7463.041, -4294.618, 157.265, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 20, 2, 258687, -7436.622, -4301.382, 156.822, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 20, 3, 258042, -7438.597, -4281.811, 156.673, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 20, 4, 258042, -7434.587, -4296.894, 156.799, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 20, 5, 258042, -7436.958, -4306.639, 156.943, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 25, 0, 258042, -7308.979, -4316.354, 175.505, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 25, 1, 258042, -7304.604, -4314.944, 176.147, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 31, 0, 258100, -7249.938, -4191.559, 211.821, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 31, 1, 258038, -7251.722, -4194.766, 210.721, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 31, 2, 258038, -7243.052, -4194.637, 210.82, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 34, 0, 258100, -7256.124, -4141.592, 235.553, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 34, 1, 258038, -7254.785, -4137.441, 236.759, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 34, 2, 258038, -7259.403, -4140.634, 236.257, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 37, 0, 258042, -7268.809, -4078.956, 256.004, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 37, 1, 258042, -7271.114, -4074.668, 256.164, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 38, 0, 258040, -7242.638, -4094.323, 247.459, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 38, 1, 258100, -7251.706, -4072.586, 254.126, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 38, 2, 258040, -7255.171, -4072.923, 254.058, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 41, 0, 258038, -7283.049, -4034.719, 262.672, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 41, 1, 258038, -7287.5, -4030.589, 262.968, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 43, 0, 257900, -7278.932, -4018.946, 263.037, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 43, 1, 257900, -7263.391, -4015.009, 263.132, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 43, 2, 257900, -7254.318, -4019.852, 263.653, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 43, 3, 257900, -7263.496, -4028.746, 263.037, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 47, 0, 258100, -7315.034, -4002.873, 264.509, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 48, 0, 258964, -7319.526, -4019.04, 264.599, 'boss', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 48, 1, 258100, -7331.556, -4020.311, 264.385, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 48, 2, 258040, -7326.181, -4033.311, 264.492, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 49, 0, 258038, -7314.106, -4053.686, 262.953, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 49, 1, 258100, -7310.637, -4057.526, 261.785, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 49, 2, 258038, -7305.05, -4059.91, 263.29, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 49, 3, 257900, -7328.874, -4063.101, 262.744, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 49, 4, 257900, -7312.713, -4071.243, 263.265, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 49, 5, 257900, -7325.311, -4074.556, 261.606, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 50, 0, 258040, -7329.198, -4134.288, 258.056, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 50, 1, 258038, -7330.863, -4139.401, 258.504, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 51, 0, 258100, -7300.261, -4165.58, 253.731, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 51, 1, 258040, -7297.834, -4162.613, 253.901, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 51, 2, 258104, -7302.687, -4168.765, 253.697, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 53, 0, 257885, -7315.552, -4244.609, 244.581, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 2, 53, 1, 257885, -7326.717, -4250.522, 244.675, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

-- Leg 3
DELETE FROM `ai_dungeon_step_unit`
  WHERE @g_kroldok_0145 = 1 AND `plan` = 'kroldok_stronghold' AND `leg` = 3
  AND `seq` IN (1,2,3,5,6,7,8,9,10,11,12,13,14,15,16);
DELETE FROM `ai_dungeon_step`
  WHERE @g_kroldok_0145 = 1 AND `plan` = 'kroldok_stronghold' AND `leg` = 3
  AND `seq` IN (5,6,7,8,9,10,11,12,13,14,15,16);
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 3, 5, 'pull', 0, -7373.368, -4448.773, 171.69, 21.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '258042,258687,258104', 'guards in the west pen'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 3, 6, 'pull', 0, -7312.25, -4415.488, 169.823, 26.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '262067,258687', 'east caster and the brutes above it'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 3, 7, 'pull', 0, -7295.85, -4461.58, 172.92, 10.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '258687', 'pull group 6'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 3, 8, 'pull', 0, -7279.92, -4455.58, 175.53, 10.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '262067', 'pull group 7'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 3, 9, 'move', 0, -7295.85, -4461.58, 172.92, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'stand on the cleared road at the near end of the boss patrol'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 3, 10, 'boss', 259281, -7247.868, -4493.941, 176.979, 36.0, 0, 0, 0, 0, 0, 0, 0, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '259283,259285,262065', 'boss'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 3, 11, 'pull', 0, -7287.34, -4482.74, 175.1, 16.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '262065,262067', 'pen guards on the outside of the boss patrol'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 3, 12, 'pull', 0, -7273.972, -4518.538, 177.813, 25.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '262067,262065', 'guards and the wandering caster on the south road'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 3, 13, 'pull', 0, -7208.698, -4558.086, 179.755, 13.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '258687', 'pull group 12'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 3, 14, 'pull', 0, -7207.34, -4581.29, 180.95, 10.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '259256', 'pull group 13'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 3, 15, 'pull', 0, -7234.391, -4519.141, 178.226, 13.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '262065,262067', 'casters east of the boss lane'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 3, 1, 0, 258104, -7434.819, -4349.828, 159.28, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 3, 2, 0, 258687, -7452.236, -4343.725, 158.572, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 3, 3, 0, 258687, -7400.027, -4382.447, 162.303, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 3, 5, 0, 258042, -7371.042, -4432.884, 171.532, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 3, 5, 1, 258687, -7373.702, -4440.839, 171.51, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 3, 5, 2, 258687, -7373.368, -4448.773, 171.69, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 3, 5, 3, 258104, -7366.518, -4454.205, 171.526, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 3, 5, 4, 258042, -7364.355, -4458.04, 171.543, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 3, 6, 0, 262067, -7312.25, -4415.488, 169.823, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 3, 6, 1, 258687, -7329.21, -4402.542, 167.946, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 3, 6, 2, 258687, -7327.349, -4397.628, 167.733, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 3, 7, 0, 258687, -7295.85, -4461.58, 172.92, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 3, 8, 0, 262067, -7279.92, -4455.58, 175.53, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 3, 10, 0, 259281, -7247.868, -4493.941, 176.979, 'boss', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 3, 10, 1, 259283, -7253.88, -4485.86, 177.18, 'first', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 3, 10, 2, 259285, -7253.72, -4485.38, 177.2, 'first', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 3, 10, 3, 262065, -7236.722, -4492.67, 177.945, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 3, 10, 4, 262065, -7231.649, -4494.762, 178.099, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 3, 11, 0, 262065, -7296.458, -4484.578, 174.915, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 3, 11, 1, 262067, -7292.83, -4486.69, 175.24, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 3, 11, 2, 262065, -7293.486, -4490.799, 175.667, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 3, 12, 0, 262067, -7277.61, -4514.14, 177.49, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 3, 12, 1, 262065, -7273.972, -4518.538, 177.813, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 3, 12, 2, 262065, -7256.971, -4521.677, 177.923, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 3, 13, 0, 258687, -7208.698, -4558.086, 179.755, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 3, 14, 0, 259256, -7207.34, -4581.29, 180.95, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 3, 15, 0, 262065, -7231.252, -4509.846, 178.204, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 3, 15, 1, 262067, -7236.946, -4523.705, 178.234, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 3, 15, 2, 262065, -7234.974, -4523.872, 178.239, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

-- Leg 4
DELETE FROM `ai_dungeon_step_unit`
  WHERE @g_kroldok_0145 = 1 AND `plan` = 'kroldok_stronghold' AND `leg` = 4
  AND `seq` IN (1,4,6,8,10,12,13,16,20,21,22,24,25,27,28,29,30,31,32,33,34,35,37,39,41);
DELETE FROM `ai_dungeon_step`
  WHERE @g_kroldok_0145 = 1 AND `plan` = 'kroldok_stronghold' AND `leg` = 4
  AND `seq` IN (1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31,32,33,34,35);
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 4, 1, 'pull', 0, -7220.773, -4472.013, 177.988, 10.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '262067', 'two casters before the climb'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 4, 2, 'move', 0, -7218.08, -4475.79, 178.25, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 4 upper route 2/19 (mesh route leg 3 boss -> leg 4 pull group 0 approach, 584.4 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 4, 3, 'move', 0, -7198.75, -4455.08, 191.04, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 4 upper route 3/19 (mesh route leg 3 boss -> leg 4 pull group 0 approach, 584.4 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 4, 4, 'pull', 0, -7202.854, -4442.534, 191.957, 10.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '258042,258104', 'guards on the lower bridge approach'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 4, 5, 'move', 0, -7178.44, -4431.21, 191.66, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 4 upper route 4/19 (mesh route leg 3 boss -> leg 4 pull group 0 approach, 584.4 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 4, 6, 'pull', 0, -7147.984, -4399.153, 187.485, 13.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '258687', 'brutes at the bend before the bridge'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 4, 7, 'move', 0, -7159.71, -4407.33, 187.68, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 4 upper route 5/19 (mesh route leg 3 boss -> leg 4 pull group 0 approach, 584.4 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 4, 8, 'move', 0, -7134.2, -4392.33, 187.2, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 4 upper route 6/19 (mesh route leg 3 boss -> leg 4 pull group 0 approach, 584.4 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 4, 9, 'move', 0, -7107.8, -4382.74, 199.92, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 4 upper route 7/19 (mesh route leg 3 boss -> leg 4 pull group 0 approach, 584.4 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 4, 10, 'pull', 0, -7087.09, -4378.152, 208.174, 10.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '258687', 'guard before the bridge'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 4, 11, 'move', 0, -7080.27, -4377.64, 208.36, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 4 upper route 8/19 (mesh route leg 3 boss -> leg 4 pull group 0 approach, 584.4 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 4, 12, 'pull', 0, -7048.96, -4368.15, 210.56, 15.7, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '257885', 'cleared on the way up: leg 4 pull group 9'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 4, 13, 'move', 0, -7051.64, -4379.48, 211.6, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 4 upper route 9/19 (mesh route leg 3 boss -> leg 4 pull group 0 approach, 584.4 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 4, 14, 'move', 0, -7030.95, -4399.67, 217.1, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 4 upper route 10/19 (mesh route leg 3 boss -> leg 4 pull group 0 approach, 584.4 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 4, 15, 'move', 0, -7012.3, -4420.56, 215.63, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 4 upper route 11/19 (mesh route leg 3 boss -> leg 4 pull group 0 approach, 584.4 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 4, 16, 'pull', 0, -6990.945, -4439.936, 221.262, 10.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '257888', 'single guard at the turn up to the bridge'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 4, 17, 'move', 0, -6993.27, -4444.23, 222.26, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 4 upper route 12/19 (mesh route leg 3 boss -> leg 4 pull group 0 approach, 584.4 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 4, 18, 'move', 0, -6981.81, -4470.99, 231.47, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 4 upper route 13/19 (mesh route leg 3 boss -> leg 4 pull group 0 approach, 584.4 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 4, 19, 'move', 0, -6993.07, -4498.4, 242.56, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 4 upper route 14/19 (mesh route leg 3 boss -> leg 4 pull group 0 approach, 584.4 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 4, 20, 'pull', 0, -7004.793, -4528.568, 240.817, 10.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '258687', 'wandering brute at the top of the ramp'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 4, 21, 'pull', 0, -7026.707, -4514.039, 240.149, 29.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '258687,257885,257888', 'guards on the final ramp to the upper road'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 4, 22, 'move', 0, -7018.2, -4512.91, 240.87, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 4 upper route 15/19 (mesh route leg 3 boss -> leg 4 pull group 0 approach, 584.4 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 4, 23, 'move', 0, -7046.36, -4508.24, 241.08, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 4 upper route 16/19 (mesh route leg 3 boss -> leg 4 pull group 0 approach, 584.4 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 4, 24, 'move', 0, -7073.64, -4501.94, 241.71, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 4 upper route 17/19 (mesh route leg 3 boss -> leg 4 pull group 0 approach, 584.4 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 4, 25, 'move', 0, -7100.08, -4487.81, 243.04, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 4 upper route 18/19 (mesh route leg 3 boss -> leg 4 pull group 0 approach, 584.4 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 4, 26, 'move', 0, -7123.82, -4472.96, 243.38, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'leg 4 upper route 19/19 (mesh route leg 3 boss -> leg 4 pull group 0 approach, 584.4 yd)'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 4, 27, 'move', 0, -7140.78, -4462.35, 243.75, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'use the existing floor point before the next fight'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 4, 28, 'boss', 264773, -7166.471, -4441.554, 244.471, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '257888', 'boss'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 4, 29, 'move', 0, -7145.689, -4437.448, 183.732, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'use the existing floor point before the next fight'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 4, 30, 'pull', 0, -7133.92, -4434.76, 185.37, 10.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '258687', 'pull group 1'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 4, 31, 'pull', 0, -7184.975, -4375.432, 187.555, 18.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '258687', 'pull group 2'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 4, 32, 'move', 0, -7200.244, -4395.405, 242.101, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'use the existing floor point before the next fight'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 4, 33, 'pull', 0, -7220.44, -4390.84, 242.8, 13.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '257888,257885', 'upper bridge guard and both Centurions'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 4, 34, 'move', 0, -7225.07, -4384.06, 244.26, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'upper bridge turn after the Centurions'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 4, 35, 'move', 0, -7250.23, -4356.68, 245.5, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'upper bridge landing'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 4, 36, 'move', 0, -7294.08, -4289.56, 244.62, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'end of the upper bridge'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 4, 37, 'pull', 0, -7235.583, -4304.283, 187.608, 12.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '258042,258104', 'lower road guards before the wall'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 4, 38, 'move', 0, -7227.758, -4301.405, 188.962, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'lower road after the guard group'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 4, 39, 'pull', 0, -7184.601, -4294.689, 187.846, 23.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '258687,258042,258104', 'lower road patrol and two nearby guards'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 4, 40, 'move', 0, -7102.919, -4269.162, 207.969, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'use the existing floor point before the next fight'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 4, 41, 'pull', 0, -7102.3, -4251.05, 209.03, 17.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '257888', 'pull group 8'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 4, 1, 0, 262067, -7221.312, -4469.792, 177.883, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 4, 1, 1, 262067, -7220.234, -4474.233, 178.093, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 4, 4, 0, 258042, -7205.783, -4441.236, 191.923, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 4, 4, 1, 258042, -7199.877, -4441.384, 192.032, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 4, 4, 2, 258104, -7202.901, -4444.981, 191.917, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 4, 6, 0, 258687, -7150.039, -4404.952, 187.432, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 4, 6, 1, 258687, -7145.929, -4393.354, 187.538, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 4, 10, 0, 258687, -7087.09, -4378.152, 208.174, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 4, 12, 0, 257885, -7044.052, -4365.307, 210.072, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 4, 12, 1, 257885, -7053.684, -4371.266, 209.71, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 4, 16, 0, 257888, -6990.945, -4439.936, 221.262, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 4, 20, 0, 258687, -7004.793, -4528.568, 240.817, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 4, 21, 0, 258687, -7048.696, -4515.396, 240.802, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 4, 21, 1, 257885, -7018.728, -4513.274, 239.823, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 4, 21, 2, 257888, -7012.698, -4513.446, 239.823, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 4, 28, 0, 264773, -7166.47, -4441.55, 244.45, 'boss', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 4, 28, 1, 257888, -7171.59, -4451.16, 244.64, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 4, 28, 2, 257888, -7156.37, -4436.44, 244.53, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 4, 30, 0, 258687, -7134.312, -4434.946, 185.029, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 4, 31, 0, 258687, -7186.392, -4364.477, 187.567, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 4, 31, 1, 258687, -7183.558, -4386.386, 187.543, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 4, 33, 0, 257888, -7213.81, -4397.51, 242.99, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 4, 33, 1, 257885, -7228.688, -4391.972, 243.44, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 4, 33, 2, 257885, -7218.856, -4383.022, 243.374, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 4, 37, 0, 258042, -7238.885, -4306.455, 186.499, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 4, 37, 1, 258042, -7238.389, -4300.479, 187.17, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 4, 37, 2, 258104, -7235.583, -4304.283, 187.608, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 4, 39, 0, 258687, -7197.744, -4284.04, 189.061, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 4, 39, 1, 258042, -7183.616, -4295.753, 187.417, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 4, 39, 2, 258042, -7180.917, -4296.378, 187.437, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 4, 39, 3, 258104, -7176.127, -4302.583, 187.467, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 4, 41, 0, 257888, -7101.868, -4258.942, 207.515, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 4, 41, 1, 257888, -7105.385, -4247.262, 211.252, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 4, 41, 2, 257888, -7098.874, -4250.939, 207.55, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

-- Leg 5
DELETE FROM `ai_dungeon_step_unit`
  WHERE @g_kroldok_0145 = 1 AND `plan` = 'kroldok_stronghold' AND `leg` = 5
  AND `seq` IN (1,2,3,4,5,6);
DELETE FROM `ai_dungeon_step`
  WHERE @g_kroldok_0145 = 1 AND `plan` = 'kroldok_stronghold' AND `leg` = 5
  AND `seq` IN (1,2,3,4,5);
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 5, 1, 'pull', 0, -6944.053, -4490.582, 229.956, 10.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '258687,257888', 'guard and brute on the way to the final floor'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 5, 2, 'pull', 0, -6933.12, -4537.15, 242.25, 10.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '258687', 'pull group 1'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 5, 3, 'move', 0, -6922.5, -4570.04, 240.59, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'turn across the cleared approach'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 5, 4, 'pull', 0, -6886.94, -4573.61, 241.79, 16.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, 90, 95, NULL, 0, 0, '257885,257888', 'Centurions and guards at the last bend'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 5, 5, 'move', 0, -6854.2, -4578.8, 241.35, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'rest on the cleared bend before pulling the boss and his two guards'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
  SELECT 'kroldok_stronghold', 5, 6, 'boss', 258968, -6827.17, -4583.351, 241.342, 0.0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, 90, 95, NULL, 8192, 0, '257885', 'boss'
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 5, 1, 0, 258687, -6945.556, -4488.287, 229.727, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 5, 1, 1, 257888, -6948.573, -4494.724, 230.092, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 5, 1, 2, 257888, -6938.031, -4488.734, 230.05, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 5, 2, 0, 258687, -6935.602, -4538.222, 240.304, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 5, 4, 0, 257885, -6889.24, -4571.5, 241.159, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 5, 4, 1, 257885, -6887.378, -4579.128, 241.12, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 5, 4, 2, 257888, -6882.74, -4567.306, 241.251, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 5, 4, 3, 257888, -6885.547, -4584.375, 240.981, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 5, 6, 0, 258968, -6827.17, -4583.351, 241.342, 'boss', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 5, 6, 1, 257885, -6826.03, -4577.18, 241.31, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'kroldok_stronghold', 5, 6, 2, 257885, -6826.256, -4589.499, 241.342, 'pack', ''
  FROM DUAL WHERE @g_kroldok_0145 = 1;

COMMIT;
