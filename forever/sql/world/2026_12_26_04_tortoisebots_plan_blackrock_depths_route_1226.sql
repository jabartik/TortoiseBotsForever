-- blackrock_depths: map 230, 10 legs, 965 steps, 247 pull groups, 918 unit rows
START TRANSACTION;
SET @g_brd_route_1226 := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`,
  `seq`, QUOTE(`kind`), `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED),
  CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`radius` * 1000 + 0.5) AS SIGNED), `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, QUOTE(`ledge`), IFNULL(CAST(FLOOR(`stand_leash_yd` * 1000 +
  0.5) AS SIGNED), 'N'), IFNULL(CAST(FLOOR(`step_off_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(`patrol_wait_s`, 'N'),
  IFNULL(CAST(FLOOR(`patrol_clear_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(`pull_no_healer`, 'N'),
  IFNULL(`rest_hp_pct`, 'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`),
  QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step` WHERE `plan` = 'blackrock_depths') = '965:2138090751362';
SET @g_brd_route_1226 := @g_brd_route_1226 = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, `seq`, `idx`, `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS
  SIGNED), CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM
  `ai_dungeon_step_unit` WHERE `plan` = 'blackrock_depths') = '928:2017185252964';
INSERT INTO `ai_route_skip` (`file`, `map`, `skipped`) SELECT
  '2026_12_26_04_tortoisebots_plan_blackrock_depths_route_1226.sql', 230, @g_brd_route_1226 = 0 FROM DUAL
  ON DUPLICATE KEY UPDATE `skipped` = LEAST(`skipped`, @g_brd_route_1226 = 0);
SELECT @g_brd_route_1226 AS guard_expect_1;

DELETE FROM `ai_dungeon_step`
  WHERE `plan` = 'blackrock_depths' AND `leg` = 1 AND `seq` IN (97, 98, 282, 283) AND @g_brd_route_1226 = 1;
DELETE FROM `ai_dungeon_step`
  WHERE `plan` = 'blackrock_depths' AND `leg` = 3 AND `seq` IN (73, 74) AND @g_brd_route_1226 = 1;
DELETE FROM `ai_dungeon_step`
  WHERE `plan` = 'blackrock_depths' AND `leg` = 5 AND `seq` BETWEEN 7 AND 10 AND @g_brd_route_1226 = 1;
DELETE FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'blackrock_depths' AND `leg` = 1 AND `seq` = 96 AND `idx` = 3 AND @g_brd_route_1226 = 1;
DELETE FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'blackrock_depths' AND `leg` = 1 AND `seq` = 283 AND @g_brd_route_1226 = 1;
DELETE FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'blackrock_depths' AND `leg` = 3 AND `seq` IN (73, 74) AND @g_brd_route_1226 = 1;
DELETE FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'blackrock_depths' AND `leg` = 5 AND `seq` = 9 AND @g_brd_route_1226 = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
SELECT 'blackrock_depths', 1, 97, 'rest', 0, 653.3400268554688, -190.50999450683594, -35.529998779296875, 0, 0,
  0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '',
  'full rest before groups 41 and 42'
FROM DUAL WHERE @g_brd_route_1226 = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
SELECT 'blackrock_depths', 1, 98, 'pull', 0, 650.4840087890625, -168.6060028076172, -35.51599884033203, 6, 0, 0,
  0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '8902',
  'the one left over from groups 39 and 40, pulled alone from the east stand'
FROM DUAL WHERE @g_brd_route_1226 = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
SELECT 'blackrock_depths', 1, 282, 'move', 0, 672.5, -94, -71.38899993896484, 0, 0, 0, 0, 0, 0, 0, 0, NULL,
  NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
  'h-repeat2: was group 47 stand; no first group-47 pull (161462)'
FROM DUAL WHERE @g_brd_route_1226 = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
SELECT 'blackrock_depths', 1, 283, 'move', 0, 672.5, -94, -71.38899993896484, 0, 0, 0, 0, 0, 0, 0, 0, NULL,
  NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
  'h-repeat2: was group 47 pull (row 636 pulls it)'
FROM DUAL WHERE @g_brd_route_1226 = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
SELECT 'blackrock_depths', 3, 73, 'pull', 0, 799.0999755859375, -266.45001220703125, -43.150001525878906, 13, 0,
  0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '8892,8896,8914,8913,8894',
  'pull group 20 (seq 39 until r4: pulled before groups 16-19; brd3-e: the group 17 fight drew it)'
FROM DUAL WHERE @g_brd_route_1226 = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
SELECT 'blackrock_depths', 3, 74, 'pull', 0, 814.9500122070312, -300.92999267578125, -43.209999084472656, 13, 0,
  0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '8896,8892,8922',
  'pull group 15'
FROM DUAL WHERE @g_brd_route_1226 = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
SELECT 'blackrock_depths', 5, 7, 'rest', 0, 735.52001953125, -114.77999877929688, -71.88999938964844, 0, 0, 0,
  0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '',
  'h-brd3 v5: rest at the pull stand, not beside 161462'
FROM DUAL WHERE @g_brd_route_1226 = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
SELECT 'blackrock_depths', 5, 8, 'move', 0, 719, -107, -71.5, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL,
  NULL, NULL, NULL, NULL, NULL, 0, 0, '',
  'v6: middle of the gap beside 161462'
FROM DUAL WHERE @g_brd_route_1226 = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
SELECT 'blackrock_depths', 5, 9, 'move', 0, 720, -92.5, -71.19999694824219, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
  NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
  'v6: middle of the gap beside 161462'
FROM DUAL WHERE @g_brd_route_1226 = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`,
  `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`,
  `comment`)
SELECT 'blackrock_depths', 5, 10, 'move', 0, 702, -79, -70.80000305175781, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
  NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
  'v6: middle of the gap beside 161462'
FROM DUAL WHERE @g_brd_route_1226 = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'blackrock_depths', 1, 98, 0, 8902, 650.4840087890625, -168.6060028076172, -35.51599884033203, 'pack', ''
  FROM DUAL WHERE @g_brd_route_1226 = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'blackrock_depths', 3, 73, 0, 8892, 797.0230102539062, -259.1109924316406, -43.13199996948242, 'pack', ''
  FROM DUAL WHERE @g_brd_route_1226 = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'blackrock_depths', 3, 73, 1, 8896, 794.885009765625, -266.32000732421875, -43.19499969482422, 'pack', ''
  FROM DUAL WHERE @g_brd_route_1226 = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'blackrock_depths', 3, 73, 2, 8896, 798.2899780273438, -262.8800048828125, -43.137001037597656, 'pack', ''
  FROM DUAL WHERE @g_brd_route_1226 = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'blackrock_depths', 3, 73, 3, 8914, 797.5789794921875, -270.5360107421875, -43.194000244140625, 'pack', ''
  FROM DUAL WHERE @g_brd_route_1226 = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'blackrock_depths', 3, 73, 4, 8913, 802.7949829101562, -267.72601318359375, -43.11600112915039, 'pack', ''
  FROM DUAL WHERE @g_brd_route_1226 = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'blackrock_depths', 3, 73, 5, 8894, 804.0239868164062, -272.1050109863281, -43.1349983215332, 'pack', ''
  FROM DUAL WHERE @g_brd_route_1226 = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'blackrock_depths', 3, 74, 0, 8896, 810.9169921875, -304.76800537109375, -43.209999084472656, 'pack', ''
  FROM DUAL WHERE @g_brd_route_1226 = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'blackrock_depths', 3, 74, 1, 8896, 813.4600219726562, -303.4330139160156, -43.209999084472656, 'pack', ''
  FROM DUAL WHERE @g_brd_route_1226 = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'blackrock_depths', 3, 74, 2, 8892, 818.2150268554688, -301.7749938964844, -43.209999084472656, 'pack', ''
  FROM DUAL WHERE @g_brd_route_1226 = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'blackrock_depths', 3, 74, 3, 8922, 822.1829833984375, -298.62701416015625, -43.209999084472656, 'pack', ''
  FROM DUAL WHERE @g_brd_route_1226 = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'blackrock_depths', 3, 74, 4, 8896, 809.9619750976562, -296.0429992675781, -43.209999084472656, 'pack', ''
  FROM DUAL WHERE @g_brd_route_1226 = 1;
COMMIT;
