-- the_shapers_terrace: map 3001, 6 legs, 199 steps, 172 pull groups, 341 unit rows
-- Split the long entrance move along the lead bot's sampled descent before the party swims out of the pool.
-- A direct move to the pool would exceed the run's 14 yd drop limit.
-- Accept the shipped coordinates and their six-digit dump values.
START TRANSACTION;
SET @g_sht_first_drop := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`,
  `seq`, QUOTE(`kind`), `entry`, HEX(ST_AsWKB(POINT(`x`, 0))), HEX(ST_AsWKB(POINT(`y`, 0))), HEX(ST_AsWKB(POINT(`z`,
  0))), HEX(ST_AsWKB(POINT(`radius`, 0))), `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`,
  `object_state`, QUOTE(`ledge`), IFNULL(HEX(ST_AsWKB(POINT(`stand_leash_yd`, 0))), 'N'),
  IFNULL(HEX(ST_AsWKB(POINT(`step_off_yd`, 0))), 'N'), IFNULL(`patrol_wait_s`, 'N'),
  IFNULL(HEX(ST_AsWKB(POINT(`patrol_clear_yd`, 0))), 'N'), IFNULL(`pull_no_healer`, 'N'), IFNULL(`rest_hp_pct`, 'N'),
  IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`), QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_step`
  WHERE `plan` = 'the_shapers_terrace' AND `leg` = 0) IN ('78:179361117738', '78:179843128098');
SET @g_sht_first_drop := @g_sht_first_drop = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, `seq`, `idx`, `entry`, HEX(ST_AsWKB(POINT(`x`, 0))), HEX(ST_AsWKB(POINT(`y`, 0))),
  HEX(ST_AsWKB(POINT(`z`, 0))), QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'the_shapers_terrace' AND `leg` = 0) IN ('157:332732456489');
INSERT INTO `ai_route_skip` (`file`, `map`, `skipped`) SELECT
  '2026_12_28_02_tortoisebots_plan_the_shapers_terrace_first_drop.sql', 3001, @g_sht_first_drop = 0
  FROM DUAL ON DUPLICATE KEY UPDATE `skipped` = LEAST(`skipped`, @g_sht_first_drop = 0);
SELECT @g_sht_first_drop AS guard_expect_1;

UPDATE `ai_dungeon_step` SET `seq` = `seq` + 100
  WHERE @g_sht_first_drop = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 0 AND `seq` BETWEEN 1 AND 77;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 100
  WHERE @g_sht_first_drop = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 0 AND `seq` BETWEEN 1 AND 77;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 98
  WHERE @g_sht_first_drop = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 0 AND `seq` BETWEEN 101 AND 177;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 98
  WHERE @g_sht_first_drop = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 0 AND `seq` BETWEEN 101 AND 177;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `comment`)
  SELECT 'the_shapers_terrace', 0, 1, 'move', -5912.46, -979.51, 59.21, 'upper descent'
  FROM DUAL WHERE @g_sht_first_drop = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `comment`)
  SELECT 'the_shapers_terrace', 0, 2, 'move', -5901.19, -996.42, 28.67, 'lower descent'
  FROM DUAL WHERE @g_sht_first_drop = 1;

COMMIT;
