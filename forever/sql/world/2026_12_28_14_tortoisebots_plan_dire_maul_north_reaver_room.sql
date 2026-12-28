-- dire_maul_north: map 429, 5 legs, 196 steps, 75 pull groups, 235 unit rows
-- The stand has no nearby cover. The earlier rest point is beyond the Warlock's opening cast range.
START TRANSACTION;
SET @g_dmn_reaver_room := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`,
  `seq`, QUOTE(`kind`), `entry`, HEX(ST_AsWKB(POINT(`x`, 0))), HEX(ST_AsWKB(POINT(`y`, 0))), HEX(ST_AsWKB(POINT(`z`,
  0))), HEX(ST_AsWKB(POINT(`radius`, 0))), `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`,
  `object_state`, QUOTE(`ledge`), IFNULL(HEX(ST_AsWKB(POINT(`stand_leash_yd`, 0))), 'N'),
  IFNULL(HEX(ST_AsWKB(POINT(`step_off_yd`, 0))), 'N'), IFNULL(`patrol_wait_s`, 'N'),
  IFNULL(HEX(ST_AsWKB(POINT(`patrol_clear_yd`, 0))), 'N'), IFNULL(`pull_no_healer`, 'N'), IFNULL(`rest_hp_pct`, 'N'),
  IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`), QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_step`
  WHERE `plan` = 'dire_maul_north' AND `leg` = 3 AND `seq` IN (20,21,22))
  IN ('3:6013142669', '3:2728527604', '3:4153515559', '3:4620737089');
SET @g_dmn_reaver_room := @g_dmn_reaver_room = 1 AND (SELECT CONCAT(COUNT(*), ':',
  COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`, `idx`, `entry`, HEX(ST_AsWKB(POINT(`x`, 0))),
  HEX(ST_AsWKB(POINT(`y`, 0))), HEX(ST_AsWKB(POINT(`z`, 0))), QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM
  `ai_dungeon_step_unit`
  WHERE `plan` = 'dire_maul_north' AND `leg` = 3 AND `seq` = 22) IN ('3:7374807348');
SET @g_dmn_reaver_room := @g_dmn_reaver_room = 1 AND (SELECT CONCAT(COUNT(*), ':',
  COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `map`, QUOTE(`cc_priority`), QUOTE(`cc_always`),
  QUOTE(`kill_first`), QUOTE(`cc_never`), QUOTE(`interrupt_spells`), QUOTE(`source`), QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_plan`
  WHERE `plan` = 'dire_maul_north') IN ('1:1843599876', '1:3074471254');
INSERT INTO `ai_route_skip` (`file`, `map`, `skipped`) SELECT
  '2026_12_28_14_tortoisebots_plan_dire_maul_north_reaver_room.sql', 429, @g_dmn_reaver_room = 0 FROM DUAL ON DUPLICATE
  KEY UPDATE `skipped` = LEAST(`skipped`, @g_dmn_reaver_room = 0);
SELECT @g_dmn_reaver_room AS guard_expect_1;

UPDATE `ai_dungeon_plan` SET `cc_always` = '11450'
WHERE @g_dmn_reaver_room = 1 AND `plan` = 'dire_maul_north';

UPDATE `ai_dungeon_step`
SET `flags` = 67149824, `rest_hp_pct` = 100, `rest_mana_pct` = 100, `entries` = '11450,11448',
  `comment` = 'Control Reavers on the pull, fight back at the earlier rest point and focus active Reavers first'
WHERE @g_dmn_reaver_room = 1 AND `plan` = 'dire_maul_north' AND `leg` = 3 AND `seq` = 22;
COMMIT;
