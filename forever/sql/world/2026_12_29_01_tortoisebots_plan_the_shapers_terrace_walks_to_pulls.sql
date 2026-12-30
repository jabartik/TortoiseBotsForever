-- the_shapers_terrace: map 3001, 6 legs, 197 steps, 168 pull groups, 336 unit rows
-- The tar-pit packs of legs 1 and 2 move out of the route and four via walk points go in (h-shtb-1229).
-- All or nothing: one content guard over every step and unit row of the plan; a second run changes nothing.
START TRANSACTION;
SET @g_sht_walks := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`,
  QUOTE(`kind`), `entry`, HEX(ST_AsWKB(POINT(`x`, 0))), HEX(ST_AsWKB(POINT(`y`, 0))), HEX(ST_AsWKB(POINT(`z`, 0))),
  HEX(ST_AsWKB(POINT(`radius`, 0))), `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`,
  QUOTE(`ledge`), IFNULL(HEX(ST_AsWKB(POINT(`stand_leash_yd`, 0))), 'N'), IFNULL(HEX(ST_AsWKB(POINT(`step_off_yd`, 0))),
  'N'), IFNULL(`patrol_wait_s`, 'N'), IFNULL(HEX(ST_AsWKB(POINT(`patrol_clear_yd`, 0))), 'N'), IFNULL(`pull_no_healer`,
  'N'), IFNULL(`rest_hp_pct`, 'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`),
  QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step`
  WHERE `plan` = 'the_shapers_terrace') IN ('204:449616916174');
SET @g_sht_walks := @g_sht_walks = 1 AND (SELECT CONCAT(COUNT(*), ':',
  COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`, `idx`, `entry`, HEX(ST_AsWKB(POINT(`x`, 0))),
  HEX(ST_AsWKB(POINT(`y`, 0))), HEX(ST_AsWKB(POINT(`z`, 0))), QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM
  `ai_dungeon_step_unit`
  WHERE `plan` = 'the_shapers_terrace') IN ('341:740009101203');
INSERT INTO `ai_route_skip` (`file`, `map`, `skipped`) SELECT
  '2026_12_29_01_tortoisebots_plan_the_shapers_terrace_walks_to_pulls.sql', 3001, @g_sht_walks = 0 FROM DUAL ON DUPLICATE
  KEY UPDATE `skipped` = LEAST(`skipped`, @g_sht_walks = 0);
SELECT @g_sht_walks AS guard_expect_1;

-- Part 1: the tar-pit packs of legs 1 and 2 leave the route.
DELETE FROM `ai_dungeon_step_unit`
  WHERE @g_sht_walks = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` BETWEEN 6 AND 14;
DELETE FROM `ai_dungeon_step`
  WHERE @g_sht_walks = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` BETWEEN 6 AND 14;
UPDATE `ai_dungeon_step` SET `seq` = `seq` + 100
  WHERE @g_sht_walks = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` BETWEEN 15 AND 36;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 109
  WHERE @g_sht_walks = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` BETWEEN 115 AND 136;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 100
  WHERE @g_sht_walks = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` BETWEEN 15 AND 36;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 109
  WHERE @g_sht_walks = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` BETWEEN 115 AND 136;
DELETE FROM `ai_dungeon_step_unit`
  WHERE @g_sht_walks = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 2 AND `seq` IN (9,10);
DELETE FROM `ai_dungeon_step`
  WHERE @g_sht_walks = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 2 AND `seq` IN (9,10);
UPDATE `ai_dungeon_step` SET `seq` = `seq` + 100
  WHERE @g_sht_walks = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 2 AND `seq` BETWEEN 11 AND 29;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 102
  WHERE @g_sht_walks = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 2 AND `seq` BETWEEN 111 AND 129;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 100
  WHERE @g_sht_walks = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 2 AND `seq` BETWEEN 11 AND 29;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 102
  WHERE @g_sht_walks = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 2 AND `seq` BETWEEN 111 AND 129;

-- Part 2: three walk rows.
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 100
  WHERE @g_sht_walks = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 0 AND `seq` BETWEEN 64 AND 77;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 99
  WHERE @g_sht_walks = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 0 AND `seq` BETWEEN 164 AND 177;
UPDATE `ai_dungeon_step` SET `seq` = `seq` + 100
  WHERE @g_sht_walks = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 0 AND `seq` BETWEEN 64 AND 77;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 99
  WHERE @g_sht_walks = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 0 AND `seq` BETWEEN 164 AND 177;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 100
  WHERE @g_sht_walks = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` BETWEEN 4 AND 36;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 99
  WHERE @g_sht_walks = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` BETWEEN 104 AND 136;
UPDATE `ai_dungeon_step` SET `seq` = `seq` + 100
  WHERE @g_sht_walks = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` BETWEEN 4 AND 36;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 99
  WHERE @g_sht_walks = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` BETWEEN 104 AND 136;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 100
  WHERE @g_sht_walks = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 3 AND `seq` BETWEEN 13 AND 30;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 99
  WHERE @g_sht_walks = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 3 AND `seq` BETWEEN 113 AND 130;
UPDATE `ai_dungeon_step` SET `seq` = `seq` + 100
  WHERE @g_sht_walks = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 3 AND `seq` BETWEEN 13 AND 30;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 99
  WHERE @g_sht_walks = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 3 AND `seq` BETWEEN 113 AND 130;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `comment`)
  SELECT 'the_shapers_terrace', 0, 64, 'move', 0, -5682.07, -1399.4, 13.66, 0, 'via'
  FROM DUAL WHERE @g_sht_walks = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `comment`)
  SELECT 'the_shapers_terrace', 1, 4, 'move', 0, -5722.7, -1222.6, -2.0, 0, 'via'
  FROM DUAL WHERE @g_sht_walks = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `comment`)
  SELECT 'the_shapers_terrace', 3, 13, 'move', 0, -5922.1, -1649.5, 0.2, 0, 'via'
  FROM DUAL WHERE @g_sht_walks = 1;

-- Part 3: the fourth walk row.
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 100
  WHERE @g_sht_walks = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 5 AND `seq` BETWEEN 15 AND 22;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 99
  WHERE @g_sht_walks = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 5 AND `seq` BETWEEN 115 AND 122;
UPDATE `ai_dungeon_step` SET `seq` = `seq` + 100
  WHERE @g_sht_walks = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 5 AND `seq` BETWEEN 15 AND 22;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 99
  WHERE @g_sht_walks = 1 AND `plan` = 'the_shapers_terrace' AND `leg` = 5 AND `seq` BETWEEN 115 AND 122;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `comment`)
  SELECT 'the_shapers_terrace', 5, 15, 'move', 0, -5764.5, -1548.8, 3.1, 0, 'via'
  FROM DUAL WHERE @g_sht_walks = 1;
COMMIT;
