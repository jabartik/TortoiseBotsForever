-- ragefire_chasm: map 389, 9 legs, 78 steps, 50 pull groups, 96 unit rows
START TRANSACTION;
SET @g_rfc_core_0145 := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`,
  `seq`, QUOTE(`kind`), `entry`, HEX(ST_AsWKB(POINT(`x`, 0))), HEX(ST_AsWKB(POINT(`y`, 0))), HEX(ST_AsWKB(POINT(`z`,
  0))), HEX(ST_AsWKB(POINT(`radius`, 0))), `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`,
  `object_state`, QUOTE(`ledge`), IFNULL(HEX(ST_AsWKB(POINT(`stand_leash_yd`, 0))), 'N'),
  IFNULL(HEX(ST_AsWKB(POINT(`step_off_yd`, 0))), 'N'), IFNULL(`patrol_wait_s`, 'N'),
  IFNULL(HEX(ST_AsWKB(POINT(`patrol_clear_yd`, 0))), 'N'), IFNULL(`pull_no_healer`, 'N'), IFNULL(`rest_hp_pct`, 'N'),
  IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`), QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_step`
  WHERE `plan` = 'ragefire_chasm' AND `leg` IN (4,6,7,8)) IN ('45:97053892688');
SET @g_rfc_core_0145 := @g_rfc_core_0145 = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, `seq`, `idx`, `entry`, HEX(ST_AsWKB(POINT(`x`, 0))), HEX(ST_AsWKB(POINT(`y`, 0))),
  HEX(ST_AsWKB(POINT(`z`, 0))), QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'ragefire_chasm' AND `leg` IN (4,6,7,8)) IN ('63:141117900778');
INSERT INTO `ai_route_skip` (`file`, `map`, `skipped`) SELECT
  '2026_12_30_00_tortoisebots_plan_ragefire_chasm_core_0145.sql', 389, @g_rfc_core_0145 = 0 FROM DUAL
  ON DUPLICATE KEY UPDATE `skipped` = LEAST(`skipped`, @g_rfc_core_0145 = 0);
SELECT @g_rfc_core_0145 AS guard_expect_1;

-- The patrol still passes the approach on its long lap. Its spawn is farther down the slope.
UPDATE `ai_dungeon_step_unit` SET `x` = -176.762, `y` = 11.728, `z` = -31.612, `role` = 'patrol'
  WHERE @g_rfc_core_0145 = 1 AND `plan` = 'ragefire_chasm' AND `leg` = 4 AND `seq` = 16 AND `idx` = 0;
UPDATE `ai_dungeon_step` SET `patrol_wait_s` = 200
  WHERE @g_rfc_core_0145 = 1 AND `plan` = 'ragefire_chasm' AND `leg` = 4 AND `seq` = 16;

-- The patrol now passes the boss and the preceding pack. Shoot from the existing ledge after the boss.
UPDATE `ai_dungeon_step_unit` SET `x` = -247.37, `y` = 140.41, `z` = -18.69
  WHERE @g_rfc_core_0145 = 1 AND `plan` = 'ragefire_chasm' AND `leg` = 7 AND `seq` = 1 AND `entry` = 11323;
UPDATE `ai_dungeon_step` SET `x` = -247.37, `y` = 140.41, `z` = -18.69, `flags` = 8192, `patrol_wait_s` = 165
  WHERE @g_rfc_core_0145 = 1 AND `plan` = 'ragefire_chasm' AND `leg` = 7 AND `seq` = 1;

-- The summoned imps have no spawn of their own.
DELETE FROM `ai_dungeon_step_unit`
  WHERE @g_rfc_core_0145 = 1 AND `plan` = 'ragefire_chasm' AND `leg` IN (6,7,8) AND `entry` = 8996;
UPDATE `ai_dungeon_step` SET `entries` = '11322,11324'
  WHERE @g_rfc_core_0145 = 1 AND `plan` = 'ragefire_chasm' AND `leg` IN (6,7,8) AND `entries` = '11322,11324,8996';
UPDATE `ai_dungeon_step` SET `entries` = '11324,11322'
  WHERE @g_rfc_core_0145 = 1 AND `plan` = 'ragefire_chasm' AND `leg` = 8 AND `seq` = 6;

COMMIT;
