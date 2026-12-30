-- razorfen_kraul: map 47, 9 legs, 536 steps, 124 pull groups, 196 unit rows
START TRANSACTION;
SET @g_rfk_sages := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`,
  QUOTE(`kind`), `entry`, HEX(ST_AsWKB(POINT(`x`, 0))), HEX(ST_AsWKB(POINT(`y`, 0))), HEX(ST_AsWKB(POINT(`z`, 0))),
  HEX(ST_AsWKB(POINT(`radius`, 0))), `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`,
  QUOTE(`ledge`), IFNULL(HEX(ST_AsWKB(POINT(`stand_leash_yd`, 0))), 'N'), IFNULL(HEX(ST_AsWKB(POINT(`step_off_yd`, 0))),
  'N'), IFNULL(`patrol_wait_s`, 'N'), IFNULL(HEX(ST_AsWKB(POINT(`patrol_clear_yd`, 0))), 'N'), IFNULL(`pull_no_healer`,
  'N'), IFNULL(`rest_hp_pct`, 'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`),
  QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step`
  WHERE `plan` = 'razorfen_kraul') IN ('534:1132146598480',
  '534:1131975660447'); -- the second sum: the same rows after a dump and restore of release 0.4.1
SET @g_rfk_sages := @g_rfk_sages = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, `seq`, `idx`, `entry`, HEX(ST_AsWKB(POINT(`x`, 0))), HEX(ST_AsWKB(POINT(`y`, 0))),
  HEX(ST_AsWKB(POINT(`z`, 0))), QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'razorfen_kraul') IN ('196:392193539477');
INSERT INTO `ai_route_skip` (`file`, `map`, `skipped`) SELECT
  '2026_12_30_07_tortoisebots_plan_razorfen_kraul_standing_sages.sql', 47, @g_rfk_sages = 0
  FROM DUAL ON DUPLICATE KEY UPDATE `skipped` = LEAST(`skipped`, @g_rfk_sages = 0);
SELECT @g_rfk_sages AS guard_expect_1;

-- Move the tail through a disjoint range so the primary keys stay unique in either update order.
UPDATE `ai_dungeon_step` SET `seq` = `seq` + 100
  WHERE @g_rfk_sages = 1 AND `plan` = 'razorfen_kraul' AND `leg` = 3 AND `seq` BETWEEN 28 AND 42;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 100
  WHERE @g_rfk_sages = 1 AND `plan` = 'razorfen_kraul' AND `leg` = 3 AND `seq` BETWEEN 28 AND 42;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 98
  WHERE @g_rfk_sages = 1 AND `plan` = 'razorfen_kraul' AND `leg` = 3 AND `seq` BETWEEN 128 AND 142;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 98
  WHERE @g_rfk_sages = 1 AND `plan` = 'razorfen_kraul' AND `leg` = 3 AND `seq` BETWEEN 128 AND 142;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `comment`)
  SELECT 'razorfen_kraul', 3, 28, 'move', 2152.9, 1626.5, 81.8, 'stand with sight of the two Sages'
  FROM DUAL WHERE @g_rfk_sages = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `radius`, `flags`, `entries`, `comment`)
  SELECT 'razorfen_kraul', 3, 29, 'pull', 2130.4, 1616.6, 81.75, 8, 67117056, '4518',
    'the two standing Sages, fight at the old stand'
  FROM DUAL WHERE @g_rfk_sages = 1;

UPDATE `ai_dungeon_step_unit` SET `seq` = 29, `idx` = `idx` - 1
  WHERE @g_rfk_sages = 1 AND `plan` = 'razorfen_kraul' AND `leg` = 3 AND `seq` = 25 AND `entry` = 4518;
UPDATE `ai_dungeon_step_unit` SET `idx` = 1
  WHERE @g_rfk_sages = 1 AND `plan` = 'razorfen_kraul' AND `leg` = 3 AND `seq` = 25 AND `idx` = 3;
UPDATE `ai_dungeon_step`
  SET `entries` = '4532', `comment` = 'pull group of the two 4532, stand pull from the move before it'
  WHERE @g_rfk_sages = 1 AND `plan` = 'razorfen_kraul' AND `leg` = 3 AND `seq` = 25;
COMMIT;
