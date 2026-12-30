-- blackfathom_deeps: map 48, 7 legs, 394 steps, 141 pull groups, 195 unit rows
-- The lake-floor enemy is out of reach from the shore and the route can pass it.
START TRANSACTION;

SET @bfd_lake_shore := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`,
  QUOTE(`kind`), `entry`, HEX(ST_AsWKB(POINT(`x`, 0))), HEX(ST_AsWKB(POINT(`y`, 0))), HEX(ST_AsWKB(POINT(`z`, 0))),
  HEX(ST_AsWKB(POINT(`radius`, 0))), `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`,
  QUOTE(`ledge`), IFNULL(HEX(ST_AsWKB(POINT(`stand_leash_yd`, 0))), 'N'), IFNULL(HEX(ST_AsWKB(POINT(`step_off_yd`, 0))),
  'N'), IFNULL(`patrol_wait_s`, 'N'), IFNULL(HEX(ST_AsWKB(POINT(`patrol_clear_yd`, 0))), 'N'), IFNULL(`pull_no_healer`,
  'N'), IFNULL(`rest_hp_pct`, 'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`),
  QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step`
  WHERE `plan` = 'blackfathom_deeps' AND `leg` = 2 AND `seq` = 103) IN ('1:261399378');
SET @bfd_lake_shore := @bfd_lake_shore = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, `seq`, `idx`, `entry`, HEX(ST_AsWKB(POINT(`x`, 0))), HEX(ST_AsWKB(POINT(`y`, 0))),
  HEX(ST_AsWKB(POINT(`z`, 0))), QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'blackfathom_deeps' AND `leg` = 2 AND `seq` = 103) IN ('1:176061209');
INSERT INTO `ai_route_skip` (`file`, `map`, `skipped`) SELECT
  '2026_12_29_00_tortoisebots_plan_blackfathom_deeps_lake_shore.sql', 48, @bfd_lake_shore = 0 FROM DUAL ON DUPLICATE KEY
  UPDATE `skipped` = LEAST(`skipped`, @bfd_lake_shore = 0);
SELECT @bfd_lake_shore AS guard_expect_1;

UPDATE `ai_dungeon_step` SET `kind` = 'move', `entry` = 0, `entries` = '', `radius` = 0, `flags` = 0,
  `x` = -261.000, `y` = 20.000, `z` = -55.000, `comment` = 'via: stay on the shore above the lake floor'
  WHERE @bfd_lake_shore = 1 AND `plan` = 'blackfathom_deeps' AND `leg` = 2 AND `seq` = 103;
DELETE FROM `ai_dungeon_step_unit`
  WHERE @bfd_lake_shore = 1 AND `plan` = 'blackfathom_deeps' AND `leg` = 2 AND `seq` = 103;

COMMIT;
