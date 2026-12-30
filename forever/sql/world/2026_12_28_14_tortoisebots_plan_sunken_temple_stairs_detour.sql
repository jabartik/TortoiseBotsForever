-- sunken_temple: map 109, 8 legs, 4464 steps, 102 pull groups, 343 unit rows
-- The 928.7 yd route from leg 5 seq 314 to old seq 315 exceeded the eight approach hops.
START TRANSACTION;
SET @g_st_stairs := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`,
  QUOTE(`kind`), `entry`, HEX(ST_AsWKB(POINT(`x`, 0))), HEX(ST_AsWKB(POINT(`y`, 0))), HEX(ST_AsWKB(POINT(`z`, 0))),
  HEX(ST_AsWKB(POINT(`radius`, 0))), `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`,
  QUOTE(`ledge`), IFNULL(HEX(ST_AsWKB(POINT(`stand_leash_yd`, 0))), 'N'), IFNULL(HEX(ST_AsWKB(POINT(`step_off_yd`, 0))),
  'N'), IFNULL(`patrol_wait_s`, 'N'), IFNULL(HEX(ST_AsWKB(POINT(`patrol_clear_yd`, 0))), 'N'), IFNULL(`pull_no_healer`,
  'N'), IFNULL(`rest_hp_pct`, 'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`),
  QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step`
  WHERE `plan` = 'sunken_temple' AND `leg` = 5) IN ('511:1065368565533');
SET @g_st_stairs := @g_st_stairs = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, `seq`, `idx`, `entry`, HEX(ST_AsWKB(POINT(`x`, 0))), HEX(ST_AsWKB(POINT(`y`, 0))),
  HEX(ST_AsWKB(POINT(`z`, 0))), QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'sunken_temple' AND `leg` = 5) IN ('1:3882130900');
INSERT INTO `ai_route_skip` (`file`, `map`, `skipped`) SELECT
  '2026_12_28_14_tortoisebots_plan_sunken_temple_stairs_detour.sql', 109, @g_st_stairs = 0 FROM DUAL
  ON DUPLICATE KEY UPDATE `skipped` = LEAST(`skipped`, @g_st_stairs = 0);
SELECT @g_st_stairs AS guard_expect_1;

-- Shift through unused sequence numbers to avoid collisions in either table.
UPDATE `ai_dungeon_step` SET `seq` = `seq` + 30000
  WHERE @g_st_stairs = 1 AND `plan` = 'sunken_temple' AND `leg` = 5 AND `seq` BETWEEN 315 AND 510;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 30000
  WHERE @g_st_stairs = 1 AND `plan` = 'sunken_temple' AND `leg` = 5 AND `seq` BETWEEN 315 AND 510;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 29982
  WHERE @g_st_stairs = 1 AND `plan` = 'sunken_temple' AND `leg` = 5 AND `seq` BETWEEN 30315 AND 30510;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 29982
  WHERE @g_st_stairs = 1 AND `plan` = 'sunken_temple' AND `leg` = 5 AND `seq` BETWEEN 30315 AND 30510;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `comment`)
  SELECT 'sunken_temple', 5, 315, 'move', -474.3, 61.5, -90.8, 'walk toward the south stairs'
  FROM DUAL WHERE @g_st_stairs = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `comment`)
  SELECT 'sunken_temple', 5, 316, 'move', -430.8, 73.9, -89.9, 'walk toward the south stairs'
  FROM DUAL WHERE @g_st_stairs = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `comment`)
  SELECT 'sunken_temple', 5, 317, 'move', -387.8, 81.5, -89.7, 'walk toward the south stairs'
  FROM DUAL WHERE @g_st_stairs = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `comment`)
  SELECT 'sunken_temple', 5, 318, 'move', -344.8, 92.6, -90.3, 'walk toward the south stairs'
  FROM DUAL WHERE @g_st_stairs = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `comment`)
  SELECT 'sunken_temple', 5, 319, 'move', -299.5, 91.2, -90.8, 'walk toward the south stairs'
  FROM DUAL WHERE @g_st_stairs = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `comment`)
  SELECT 'sunken_temple', 5, 320, 'move', -300.1, 44.5, -89.9, 'walk toward the south stairs'
  FROM DUAL WHERE @g_st_stairs = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `comment`)
  SELECT 'sunken_temple', 5, 321, 'move', -328.5, 47.0, -103.6, 'walk toward the south stairs'
  FROM DUAL WHERE @g_st_stairs = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `comment`)
  SELECT 'sunken_temple', 5, 322, 'move', -299.7, 47.3, -115.7, 'walk toward the south stairs'
  FROM DUAL WHERE @g_st_stairs = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `comment`)
  SELECT 'sunken_temple', 5, 323, 'move', -329.6, 50.1, -131.2, 'walk toward the south stairs'
  FROM DUAL WHERE @g_st_stairs = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `comment`)
  SELECT 'sunken_temple', 5, 324, 'move', -355.7, 82.9, -130.3, 'walk toward the south stairs'
  FROM DUAL WHERE @g_st_stairs = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `comment`)
  SELECT 'sunken_temple', 5, 325, 'move', -370.1, 46.7, -131.9, 'walk toward the south stairs'
  FROM DUAL WHERE @g_st_stairs = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `comment`)
  SELECT 'sunken_temple', 5, 326, 'move', -385.9, 23.9, -148.0, 'walk toward the south stairs'
  FROM DUAL WHERE @g_st_stairs = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `comment`)
  SELECT 'sunken_temple', 5, 327, 'move', -430.6, 13.1, -147.7, 'walk toward the south stairs'
  FROM DUAL WHERE @g_st_stairs = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `comment`)
  SELECT 'sunken_temple', 5, 328, 'move', -455.9, 6.3, -148.0, 'walk toward the south stairs'
  FROM DUAL WHERE @g_st_stairs = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `comment`)
  SELECT 'sunken_temple', 5, 329, 'move', -537.8, 31.2, -147.9, 'walk toward the south stairs'
  FROM DUAL WHERE @g_st_stairs = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `comment`)
  SELECT 'sunken_temple', 5, 330, 'move', -559.1, 49.3, -148.2, 'walk toward the south stairs'
  FROM DUAL WHERE @g_st_stairs = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `comment`)
  SELECT 'sunken_temple', 5, 331, 'move', -569.4, 38.1, -139.7, 'walk toward the south stairs'
  FROM DUAL WHERE @g_st_stairs = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `comment`)
  SELECT 'sunken_temple', 5, 332, 'move', -565.5, 22.9, -119.0, 'walk toward the south stairs'
  FROM DUAL WHERE @g_st_stairs = 1;

COMMIT;
