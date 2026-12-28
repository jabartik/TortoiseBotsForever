-- the_shapers_terrace: map 3001, 6 legs, 204 steps, 172 pull groups, 341 unit rows
-- Give the tank a closer starting point for each pull and keep the spawn points for matching.
-- The original dry route stays in place. The guard accepts the shipped floats and their six-digit dump values.
START TRANSACTION;
SET @g_sht_tar_crawlers := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`,
  `seq`, QUOTE(`kind`), `entry`, HEX(ST_AsWKB(POINT(`x`, 0))), HEX(ST_AsWKB(POINT(`y`, 0))), HEX(ST_AsWKB(POINT(`z`,
  0))), HEX(ST_AsWKB(POINT(`radius`, 0))), `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`,
  `object_state`, QUOTE(`ledge`), IFNULL(HEX(ST_AsWKB(POINT(`stand_leash_yd`, 0))), 'N'),
  IFNULL(HEX(ST_AsWKB(POINT(`step_off_yd`, 0))), 'N'), IFNULL(`patrol_wait_s`, 'N'),
  IFNULL(HEX(ST_AsWKB(POINT(`patrol_clear_yd`, 0))), 'N'), IFNULL(`pull_no_healer`, 'N'), IFNULL(`rest_hp_pct`, 'N'),
  IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`), QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_step`
  WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1) IN ('32:67189711325', '32:67462187745');
SET @g_sht_tar_crawlers := @g_sht_tar_crawlers = 1 AND (SELECT CONCAT(COUNT(*), ':',
  COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`, `idx`, `entry`, HEX(ST_AsWKB(POINT(`x`, 0))),
  HEX(ST_AsWKB(POINT(`y`, 0))), HEX(ST_AsWKB(POINT(`z`, 0))), QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM
  `ai_dungeon_step_unit`
  WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1) IN ('48:112437372521');
SET @g_sht_tar_crawlers := @g_sht_tar_crawlers = 1 AND (SELECT CONCAT(COUNT(*), ':',
  COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`, QUOTE(`kind`), `entry`, HEX(ST_AsWKB(POINT(`x`,
  0))), HEX(ST_AsWKB(POINT(`y`, 0))), HEX(ST_AsWKB(POINT(`z`, 0))), HEX(ST_AsWKB(POINT(`radius`, 0))), `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, QUOTE(`ledge`),
  IFNULL(HEX(ST_AsWKB(POINT(`stand_leash_yd`, 0))), 'N'), IFNULL(HEX(ST_AsWKB(POINT(`step_off_yd`, 0))), 'N'),
  IFNULL(`patrol_wait_s`, 'N'), IFNULL(HEX(ST_AsWKB(POINT(`patrol_clear_yd`, 0))), 'N'), IFNULL(`pull_no_healer`, 'N'),
  IFNULL(`rest_hp_pct`, 'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`),
  QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step`
  WHERE `plan` = 'the_shapers_terrace' AND `leg` = 2) IN ('28:61523298740');
SET @g_sht_tar_crawlers := @g_sht_tar_crawlers = 1 AND (SELECT CONCAT(COUNT(*), ':',
  COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`, `idx`, `entry`, HEX(ST_AsWKB(POINT(`x`, 0))),
  HEX(ST_AsWKB(POINT(`y`, 0))), HEX(ST_AsWKB(POINT(`z`, 0))), QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM
  `ai_dungeon_step_unit`
  WHERE `plan` = 'the_shapers_terrace' AND `leg` = 2) IN ('38:92370497621');
INSERT INTO `ai_route_skip` (`file`, `map`, `skipped`) SELECT
  '2026_12_28_05_tortoisebots_plan_the_shapers_terrace_tar_crawler_approaches.sql', 3001, @g_sht_tar_crawlers = 0
  FROM DUAL ON DUPLICATE KEY UPDATE `skipped` = LEAST(`skipped`, @g_sht_tar_crawlers = 0);
SELECT @g_sht_tar_crawlers AS guard_expect_1;

UPDATE `ai_dungeon_step` SET `seq` = `seq` + 100
  WHERE @g_sht_tar_crawlers = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` BETWEEN 6 AND 31;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 100
  WHERE @g_sht_tar_crawlers = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` BETWEEN 6 AND 31;
UPDATE `ai_dungeon_step` SET `seq` = 7
  WHERE @g_sht_tar_crawlers = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 106;
UPDATE `ai_dungeon_step` SET `seq` = 9
  WHERE @g_sht_tar_crawlers = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 107;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 95
  WHERE @g_sht_tar_crawlers = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` BETWEEN 108 AND 131;
UPDATE `ai_dungeon_step_unit` SET `seq` = 7
  WHERE @g_sht_tar_crawlers = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 106;
UPDATE `ai_dungeon_step_unit` SET `seq` = 9
  WHERE @g_sht_tar_crawlers = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 107;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 95
  WHERE @g_sht_tar_crawlers = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` BETWEEN 108 AND 131;

UPDATE `ai_dungeon_step` SET `flags` = 1024
  WHERE @g_sht_tar_crawlers = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` IN (7,9,13);

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `flags`, `comment`)
  SELECT 'the_shapers_terrace', 1, 6, 'move', -5736.70, -1279.60, -6.95, 0,
    'approach to Tar Crawler' FROM DUAL WHERE @g_sht_tar_crawlers = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `flags`, `comment`)
  SELECT 'the_shapers_terrace', 1, 8, 'move', -5698.20, -1280.10, -6.43, 0,
    'approach to Tar Crawler' FROM DUAL WHERE @g_sht_tar_crawlers = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `flags`, `comment`)
  SELECT 'the_shapers_terrace', 1, 10, 'move', -5698.20, -1280.10, -6.43, 64,
    'back onto the dry stand of the second Tar Crawler' FROM DUAL WHERE @g_sht_tar_crawlers = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `flags`, `comment`)
  SELECT 'the_shapers_terrace', 1, 11, 'move', -5709.20, -1255.60, -6.40, 0,
    'dry way around the tar pit' FROM DUAL WHERE @g_sht_tar_crawlers = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `flags`, `comment`)
  SELECT 'the_shapers_terrace', 1, 12, 'move', -5740.30, -1288.70, -6.83, 0,
    'approach to Tar Crawler' FROM DUAL WHERE @g_sht_tar_crawlers = 1;

UPDATE `ai_dungeon_step` SET `seq` = `seq` + 100
  WHERE @g_sht_tar_crawlers = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 2 AND `seq` BETWEEN 1 AND 27;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 100
  WHERE @g_sht_tar_crawlers = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 2 AND `seq` BETWEEN 1 AND 27;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 99
  WHERE @g_sht_tar_crawlers = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 2 AND `seq` BETWEEN 101 AND 107;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 98
  WHERE @g_sht_tar_crawlers = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 2 AND `seq` BETWEEN 108 AND 127;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 99
  WHERE @g_sht_tar_crawlers = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 2 AND `seq` BETWEEN 101 AND 107;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 98
  WHERE @g_sht_tar_crawlers = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 2 AND `seq` BETWEEN 108 AND 127;

UPDATE `ai_dungeon_step` SET `flags` = 1024
  WHERE @g_sht_tar_crawlers = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 2 AND `seq` IN (2,10);

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `comment`)
  SELECT 'the_shapers_terrace', 2, 1, 'move', -5856.00, -1280.50, -6.20, 'approach to Tar Crawlers'
  FROM DUAL WHERE @g_sht_tar_crawlers = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `comment`)
  SELECT 'the_shapers_terrace', 2, 9, 'move', -5869.50, -1300.50, -6.40, 'approach to Tar Crawlers'
  FROM DUAL WHERE @g_sht_tar_crawlers = 1;

COMMIT;
