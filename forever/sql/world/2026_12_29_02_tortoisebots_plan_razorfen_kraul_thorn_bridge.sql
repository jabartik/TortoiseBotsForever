-- razorfen_kraul: map 47, 9 legs, 534 steps, 123 pull groups, 196 unit rows
-- The terrace walk of leg 0 crosses the gap on a chain of exact hops, pulls the packs beyond it and crosses
-- back: rows 25-98 replace the shipped leg 0 rows from seq 25 on.
-- One content guard over the leg 0 step and unit rows (forever/tools/route_guard.py); one transaction. A second
-- run finds the guarded rows changed and writes nothing. Never edit this file once applied; add a newer file.
START TRANSACTION;
SET @g_rfk_bridge := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`,
  QUOTE(`kind`), `entry`, HEX(ST_AsWKB(POINT(`x`, 0))), HEX(ST_AsWKB(POINT(`y`, 0))), HEX(ST_AsWKB(POINT(`z`, 0))),
  HEX(ST_AsWKB(POINT(`radius`, 0))), `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`,
  QUOTE(`ledge`), IFNULL(HEX(ST_AsWKB(POINT(`stand_leash_yd`, 0))), 'N'), IFNULL(HEX(ST_AsWKB(POINT(`step_off_yd`, 0))),
  'N'), IFNULL(`patrol_wait_s`, 'N'), IFNULL(HEX(ST_AsWKB(POINT(`patrol_clear_yd`, 0))), 'N'), IFNULL(`pull_no_healer`,
  'N'), IFNULL(`rest_hp_pct`, 'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`),
  QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step`
  WHERE `plan` = 'razorfen_kraul' AND `leg` = 0) IN ('51:116831560409');
SET @g_rfk_bridge := @g_rfk_bridge = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, `seq`, `idx`, `entry`, HEX(ST_AsWKB(POINT(`x`, 0))), HEX(ST_AsWKB(POINT(`y`, 0))),
  HEX(ST_AsWKB(POINT(`z`, 0))), QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'razorfen_kraul' AND `leg` = 0) IN ('38:52981258475');
INSERT INTO `ai_route_skip` (`file`, `map`, `skipped`) SELECT
'2026_12_29_02_tortoisebots_plan_razorfen_kraul_thorn_bridge.sql', 47, @g_rfk_bridge = 0 FROM DUAL ON DUPLICATE KEY
UPDATE `skipped` = LEAST(`skipped`, @g_rfk_bridge = 0);
SELECT @g_rfk_bridge AS guard_expect_1;

DELETE FROM `ai_dungeon_step_unit`
  WHERE @g_rfk_bridge = 1 AND `plan` = 'razorfen_kraul' AND `leg` = 0 AND `seq` >= 25;
DELETE FROM `ai_dungeon_step`
  WHERE @g_rfk_bridge = 1 AND `plan` = 'razorfen_kraul' AND `leg` = 0 AND `seq` >= 25;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '25', 'move', '0', 2040.3499755859375, 1539.5, 77.80000305175781, 0, '0', '0', '0',
    '0', '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '64', '0', '',
    'h-rfkb: thorn bridge there'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '26', 'move_hop_exact', '0', 2048, 1542.5, 79.69999694824219, 0, '0', '0', '0', '0',
    '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '', 'h-rfkb: thorn bridge there'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '27', 'move', '0', 2048, 1542.5, 79.69999694824219, 0, '0', '0', '0', '0', '0', '0',
    '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '64', '0', '', 'h-rfkb: thorn bridge there'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '28', 'move_hop_exact', '0', 2058, 1544, 80.5, 0, '0', '0', '0', '0', '0', '0', '0',
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '', 'h-rfkb: thorn bridge there'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '29', 'move', '0', 2058, 1544, 80.5, 0, '0', '0', '0', '0', '0', '0', '0', NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, '64', '0', '', 'h-rfkb: thorn bridge there'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '30', 'move_hop_exact', '0', 2061, 1548, 80.4000015258789, 0, '0', '0', '0', '0', '0',
    '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '', 'h-rfkb: thorn bridge there'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '31', 'move', '0', 2061, 1548, 80.4000015258789, 0, '0', '0', '0', '0', '0', '0', '0',
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '64', '0', '', 'h-rfkb: thorn bridge there'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '32', 'move_hop_exact', '0', 2063, 1555, 81.30000305175781, 0, '0', '0', '0', '0',
    '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '', 'h-rfkb: thorn bridge there'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '33', 'move', '0', 2063, 1555, 81.30000305175781, 0, '0', '0', '0', '0', '0', '0',
    '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '64', '0', '', 'h-rfkb: thorn bridge there'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '34', 'move_hop_exact', '0', 2070.43994140625, 1565.5799560546875, 80.19999694824219,
    0, '0', '0', '0', '0', '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '',
    'h-rfkb: thorn bridge there'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '35', 'move', '0', 2070.43994140625, 1565.5799560546875, 80.19999694824219, 0, '0',
    '0', '0', '0', '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '',
    'h-rfkb: thorn bridge there'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '36', 'pull', '0', 2092, 1552.1700439453125, 81.12000274658203, 6, '0', '0', '0', '0',
    '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '4519,4442',
    'pull groups 14 and 15 as one fight (7.8 yd apart)'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '37', 'move', '0', 2079.39990234375, 1563.300048828125, 82.30000305175781, 0, '0',
    '0', '0', '0', '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '',
    'rest or pull stand'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '38', 'rest', '0', 2079.39990234375, 1563.300048828125, 82.30000305175781, 0, '0',
    '0', '0', '0', '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '1048576', '0', '',
    'full rest where the row before it stands'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '39', 'pull', '0', 2106.5, 1546.5, 83, 15, '0', '0', '0', '0', '0', '0', '0', NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '4516,4519',
    'pull groups 12 and 13 as one fight (12.9 yd apart), from the east'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '40', 'move', '0', 2105, 1554.5, 81.9000015258789, 0, '0', '0', '0', '0', '0', '0',
    '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '', 'rest or pull stand'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '41', 'rest', '0', 2105, 1554.5, 81.9000015258789, 0, '0', '0', '0', '0', '0', '0',
    '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '1048576', '0', '',
    'full rest where the row before it stands'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '42', 'pull', '0', 2121.330078125, 1569.75, 80.50700378417969, 10, '0', '0', '0', '0',
    '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '4516',
    'the 4516 on the terrace no row owned'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '43', 'pull', '0', 2104.139892578125, 1601.530029296875, 80.70999908447266, 24, '0',
    '0', '0', '0', '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '4442,4519,4516',
    'pull group 10, row unchanged (the 4516 12.7 yd from its east unit and the 4442 patroller of lane 800873450 join its fight: pinned)'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '44', 'move', '0', 2110, 1600, 82.0999984741211, 0, '0', '0', '0', '0', '0', '0', '0',
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '', 'rest or pull stand'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '45', 'rest', '0', 2110, 1600, 82.0999984741211, 0, '0', '0', '0', '0', '0', '0', '0',
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '1048576', '0', '',
    'full rest where the row before it stands'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '46', 'boss', '6168', 2142.989990234375, 1581.5699462890625, 80.38400268554688, 0,
    '0', '0', '0', '0', '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '4516,4442',
    'boss'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '47', 'move', '0', 2123.39990234375, 1562, 80.69999694824219, 0, '0', '0', '0', '0',
    '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '', 'rest or pull stand'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '48', 'rest', '0', 2123.39990234375, 1562, 80.69999694824219, 0, '0', '0', '0', '0',
    '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '1048576', '0', '',
    'full rest where the row before it stands'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '49', 'move', '0', 2070.43994140625, 1565.5799560546875, 80.19999694824219, 0, '0',
    '0', '0', '0', '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '64', '0', '',
    'h-rfkb: thorn bridge back'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '50', 'move_hop_exact', '0', 2063, 1555, 81.30000305175781, 0, '0', '0', '0', '0',
    '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '', 'h-rfkb: thorn bridge back'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '51', 'move', '0', 2063, 1555, 81.30000305175781, 0, '0', '0', '0', '0', '0', '0',
    '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '64', '0', '', 'h-rfkb: thorn bridge back'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '52', 'move_hop_exact', '0', 2061, 1548, 80.4000015258789, 0, '0', '0', '0', '0', '0',
    '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '', 'h-rfkb: thorn bridge back'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '53', 'move', '0', 2061, 1548, 80.4000015258789, 0, '0', '0', '0', '0', '0', '0', '0',
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '64', '0', '', 'h-rfkb: thorn bridge back'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '54', 'move_hop_exact', '0', 2058, 1544, 80.5, 0, '0', '0', '0', '0', '0', '0', '0',
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '', 'h-rfkb: thorn bridge back'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '55', 'move', '0', 2058, 1544, 80.5, 0, '0', '0', '0', '0', '0', '0', '0', NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, '64', '0', '', 'h-rfkb: thorn bridge back'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '56', 'move_hop_exact', '0', 2048, 1542.5, 79.69999694824219, 0, '0', '0', '0', '0',
    '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '', 'h-rfkb: thorn bridge back'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '57', 'move', '0', 2048, 1542.5, 79.69999694824219, 0, '0', '0', '0', '0', '0', '0',
    '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '64', '0', '', 'h-rfkb: thorn bridge back'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '58', 'move_hop_exact', '0', 2040.3499755859375, 1539.5, 77.80000305175781, 0, '0',
    '0', '0', '0', '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '',
    'h-rfkb: thorn bridge back'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '59', 'move', '0', 2040.3499755859375, 1539.5, 77.80000305175781, 0, '0', '0', '0',
    '0', '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '',
    'h-rfkb: thorn bridge back'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '60', 'move', '0', 2036.97998046875, 1535.81005859375, 81.61000061035156, 0, '0', '0',
    '0', '0', '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '',
    'h-rfka: stand for L1/24 on the way round'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '61', 'pull', '0', 2031.75, 1534.550048828125, 80.87000274658203, 14.600000381469727,
    '0', '0', '0', '0', '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '4436',
    'h-rfka L1/24: pull group 12'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '62', 'move', '0', 2032.43994140625, 1530.47998046875, 81.33999633789062, 0, '0', '0',
    '0', '0', '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '',
    'h-rfka: stand for L1/23 on the way round'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '63', 'pull', '0', 2021.030029296875, 1521.25, 79.5, 10, '0', '0', '0', '0', '0', '0',
    '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '4436', 'h-rfka L1/23: pull group 11'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '64', 'move', '0', 2032.43994140625, 1530.47998046875, 81.33999633789062, 0, '0', '0',
    '0', '0', '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '',
    'h-rfka: stand for L1/28 on the way round'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '65', 'pull', '0', 2004.75, 1530.5400390625, 81, 10, '0', '0', '0', '0', '0', '0',
    '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '4435', 'h-rfka L1/28: pull group 16'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '66', 'move', '0', 2029.050048828125, 1526.52001953125, 80.61000061035156, 0, '0',
    '0', '0', '0', '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '',
    'h-rfka: stand for L1/22 on the way round'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '67', 'pull', '0', 2019.3699951171875, 1510.510009765625, 78.62000274658203, 10, '0',
    '0', '0', '0', '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '4520',
    'h-rfka L1/22: pull group 10'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '68', 'move', '0', 2029.3599853515625, 1510.8399658203125, 78.4000015258789, 0, '0',
    '0', '0', '0', '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '',
    'h-rfka: stand for L1/21 on the way round'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '69', 'pull', '0', 2025.489990234375, 1495.760009765625, 73.75, 15.699999809265137,
    '0', '0', '0', '0', '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '4442',
    'h-rfka L1/21: pull group 9'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '70', 'move', '0', 2030.760009765625, 1492.9000244140625, 71.91999816894531, 0, '0',
    '0', '0', '0', '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '',
    'h-rfka: stand for L1/20 on the way round'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '71', 'pull', '0', 2036.760009765625, 1475.77001953125, 67.62999725341797, 10, '0',
    '0', '0', '0', '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '4442',
    'h-rfka L1/20: pull group 8'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '72', 'move', '0', 2050, 1472.989990234375, 68.33000183105469, 0, '0', '0', '0', '0',
    '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '',
    'h-rfka: stand for L1/19 on the way round'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '73', 'pull', '0', 2064.300048828125, 1459.0899658203125, 67.47000122070312, 10, '0',
    '0', '0', '0', '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '4516',
    'h-rfka L1/19: pull group 7'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '74', 'move', '0', 2066.139892578125, 1458.0400390625, 68.11000061035156, 0, '0', '0',
    '0', '0', '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '',
    'h-rfka: stand for L1/18 on the way round'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '75', 'pull', '0', 2078.7099609375, 1443.3800048828125, 66.66000366210938, 10, '0',
    '0', '0', '0', '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '4523',
    'h-rfka L1/18: pull group 6'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '76', 'move', '0', 2081.75, 1444.47998046875, 67.66999816894531, 0, '0', '0', '0',
    '0', '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '',
    'h-rfka: stand for L1/17 on the way round'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '77', 'pull', '0', 2099.469970703125, 1436.6600341796875, 63.689998626708984, 10, '0',
    '0', '0', '0', '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '4516',
    'h-rfka L1/17: pull group 5'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '78', 'move', '0', 2097.60009765625, 1440.530029296875, 64.75, 0, '0', '0', '0', '0',
    '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '',
    'h-rfka: stand for L2/1 on the way round'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '79', 'pull', '0', 2116.93994140625, 1439.5400390625, 64.0199966430664, 10, '0', '0',
    '0', '0', '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '4442',
    'h-rfka L2/1: pull group 0'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '80', 'move', '0', 2104.159912109375, 1441.7099609375, 64.91999816894531, 0, '0', '0',
    '0', '0', '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '',
    'h-rfka: stand for L2/2 on the way round'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '81', 'pull', '0', 2121.8798828125, 1432.4300537109375, 64.31999969482422,
    13.399999618530273, '0', '0', '0', '0', '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0',
    '0', '4442', 'h-rfka L2/2: pull group 1'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '82', 'move', '0', 2117.219970703125, 1448.510009765625, 66.1500015258789, 0, '0',
    '0', '0', '0', '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '',
    'h-rfka: stand for L1/37 on the way round'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '83', 'pull', '0', 2132.68994140625, 1461.1500244140625, 66.3499984741211, 10, '0',
    '0', '0', '0', '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '4516',
    'h-rfka L1/37: pull group 17'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '84', 'move', '0', 2135.35009765625, 1465.72998046875, 67.6500015258789, 0, '0', '0',
    '0', '0', '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '',
    'h-rfka: stand for L2/14 on the way round'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '85', 'pull', '0', 2152.56005859375, 1474.260009765625, 67.0999984741211, 10, '0',
    '0', '0', '0', '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '4442',
    'h-rfka L2/14: pull group 5'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '86', 'move', '0', 2147.22998046875, 1477.3599853515625, 68.83999633789062, 0, '0',
    '0', '0', '0', '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '',
    'h-rfka: stand for L1/38 on the way round'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '87', 'pull', '0', 2154.72998046875, 1494.1400146484375, 67.93000030517578, 10, '0',
    '0', '0', '0', '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '4532',
    'h-rfka L1/38: pull group 18'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '88', 'move', '0', 2150.669921875, 1481.3299560546875, 67.93000030517578, 0, '0', '0',
    '0', '0', '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '',
    'h-rfka: stand for L1/39 on the way round'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '89', 'pull', '0', 2155.969970703125, 1500.489990234375, 67.51000213623047, 10, '0',
    '0', '0', '0', '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '4516',
    'h-rfka L1/39: pull group 19'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '90', 'move', '0', 2157, 1542, 73.5, 0, '0', '0', '0', '0', '0', '0', '0', NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '',
    'stand for the next pull, north of the pack below the terrace'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '91', 'pull', '0', 2154.443115234375, 1538.072998046875, 72.63899993896484, 14, '0',
    '0', '0', '0', '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '8192', '0', '4523,4442',
    'pull groups 25, 26 and 27 as one fight: the two 4523 stand 12 yd apart and the 4442 14 yd from the second'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '92', 'move', '0', 2153, 1546, 74.5999984741211, 0, '0', '0', '0', '0', '0', '0', '0',
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '', 'to the foot of the terrace before the rest'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '93', 'rest', '0', 2153, 1546, 74.5999984741211, 0, '0', '0', '0', '0', '0', '0', '0',
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '1048576', '0', '',
    'full rest where the row before it stands'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '94', 'move', '0', 2157, 1542, 73.5, 0, '0', '0', '0', '0', '0', '0', '0', NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '', 'stand for the next pull'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '95', 'pull', '0', 2175.93994140625, 1524.4849853515625, 71.4000015258789, 10, '0',
    '0', '0', '0', '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '8192', '0', '4442',
    'pull groups 28 and 29 as one fight: the two 4442 stand 12.7 yd apart'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '96', 'move', '0', 2153, 1546, 74.5999984741211, 0, '0', '0', '0', '0', '0', '0', '0',
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0', '0', '', 'to the foot of the terrace before the rest'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '97', 'rest', '0', 2153, 1546, 74.5999984741211, 0, '0', '0', '0', '0', '0', '0', '0',
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '1048576', '0', '',
    'full rest where the row before it stands'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'razorfen_kraul', '0', '98', 'pull', '0', 2193.31005859375, 1500.1500244140625, 73.37999725341797,
    12.199999809265137, '0', '0', '0', '0', '0', '0', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, '0',
    '0', '4442,4515', 'pull group 30'
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'razorfen_kraul', '0', '36', '0', '4519', 2092.090087890625, 1556.0699462890625, 81.2770004272461, 'pack', ''
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'razorfen_kraul', '0', '36', '1', '4442', 2091.909912109375, 1548.27001953125, 80.96800231933594, 'pack', ''
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'razorfen_kraul', '0', '39', '0', '4516', 2111.929931640625, 1550.1700439453125, 81.6240005493164, 'pack', ''
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'razorfen_kraul', '0', '39', '1', '4519', 2106.030029296875, 1551.1500244140625, 81.6240005493164, 'pack', ''
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'razorfen_kraul', '0', '39', '2', '4519', 2100.010009765625, 1539.68994140625, 86.38800048828125, 'pack', ''
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'razorfen_kraul', '0', '42', '0', '4516', 2121.330078125, 1569.75, 80.50700378417969, 'pack', ''
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'razorfen_kraul', '0', '43', '0', '4442', 2101.3798828125, 1594.219970703125, 80.49299621582031, 'pack', ''
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'razorfen_kraul', '0', '43', '1', '4516', 2115.27001953125, 1580.9100341796875, 81.44599914550781, 'pack', ''
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'razorfen_kraul', '0', '43', '2', '4519', 2103.360107421875, 1601.3699951171875, 80.87899780273438, 'pack',
    ''
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'razorfen_kraul', '0', '43', '3', '4516', 2107.679931640625, 1609.010009765625, 80.77200317382812, 'pack', ''
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'razorfen_kraul', '0', '46', '0', '6168', 2142.989990234375, 1581.5699462890625, 80.38400268554688, 'boss',
    ''
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'razorfen_kraul', '0', '46', '1', '4516', 2139.5, 1588.469970703125, 80.77400207519531, 'first', ''
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'razorfen_kraul', '0', '46', '2', '4442', 2132.31005859375, 1584.010009765625, 81.5, 'first', ''
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'razorfen_kraul', '0', '61', '0', '4436', 2033.56005859375, 1530.4000244140625, 80.6500015258789, 'pack', ''
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'razorfen_kraul', '0', '61', '1', '4436', 2029.9300537109375, 1538.7099609375, 81.09100341796875, 'pack', ''
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'razorfen_kraul', '0', '63', '0', '4436', 2019.3699951171875, 1516.010009765625, 79.21199798583984, 'pack',
    ''
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'razorfen_kraul', '0', '65', '0', '4435', 2004.75, 1530.5400390625, 81, 'pack', ''
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'razorfen_kraul', '0', '67', '0', '4520', 2019.3699951171875, 1510.510009765625, 78.61799621582031, 'pack',
    ''
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'razorfen_kraul', '0', '69', '0', '4442', 2026.02001953125, 1492.06005859375, 71.84200286865234, 'pack', ''
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'razorfen_kraul', '0', '69', '1', '4442', 2020.3900146484375, 1493.4100341796875, 74.50399780273438, 'pack',
    ''
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'razorfen_kraul', '0', '71', '0', '4442', 2036.760009765625, 1475.77001953125, 67.6259994506836, 'pack', ''
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'razorfen_kraul', '0', '73', '0', '4516', 2064.300048828125, 1459.0899658203125, 67.46900177001953, 'pack',
    ''
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'razorfen_kraul', '0', '75', '0', '4523', 2078.7099609375, 1443.3800048828125, 66.66200256347656, 'pack', ''
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'razorfen_kraul', '0', '77', '0', '4516', 2099.469970703125, 1436.6600341796875, 63.68600082397461, 'pack',
    ''
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'razorfen_kraul', '0', '79', '0', '4442', 2116.93994140625, 1439.5400390625, 64.02300262451172, 'pack', ''
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'razorfen_kraul', '0', '81', '0', '4442', 2124.18994140625, 1434.8399658203125, 64.447998046875, 'pack', ''
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'razorfen_kraul', '0', '81', '1', '4442', 2119.56005859375, 1430.030029296875, 64.19100189208984, 'pack', ''
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'razorfen_kraul', '0', '83', '0', '4516', 2132.68994140625, 1461.1500244140625, 66.35199737548828, 'pack', ''
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'razorfen_kraul', '0', '85', '0', '4442', 2152.56005859375, 1474.260009765625, 67.0979995727539, 'pack', ''
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'razorfen_kraul', '0', '87', '0', '4532', 2154.72998046875, 1494.1400146484375, 67.93199920654297, 'pack', ''
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'razorfen_kraul', '0', '89', '0', '4516', 2155.969970703125, 1500.489990234375, 67.51399993896484, 'pack', ''
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'razorfen_kraul', '0', '91', '0', '4523', 2158.889892578125, 1549.530029296875, 72.01599884033203, 'pack', ''
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'razorfen_kraul', '0', '91', '1', '4523', 2152.300048828125, 1539.3900146484375, 72.9729995727539, 'pack', ''
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'razorfen_kraul', '0', '91', '2', '4442', 2152.139892578125, 1525.300048828125, 72.92900085449219, 'pack', ''
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'razorfen_kraul', '0', '95', '0', '4442', 2169.800048828125, 1522.9300537109375, 71.29100036621094, 'pack',
    ''
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'razorfen_kraul', '0', '95', '1', '4442', 2182.080078125, 1526.0400390625, 71.51000213623047, 'pack', ''
  FROM DUAL WHERE @g_rfk_bridge = 1;

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'razorfen_kraul', '0', '98', '0', '4442', 2194.780029296875, 1501.699951171875, 73.33000183105469, 'pack', ''
  FROM DUAL WHERE @g_rfk_bridge = 1;

COMMIT;
