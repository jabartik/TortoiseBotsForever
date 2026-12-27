-- shadowfang_keep: map 33, 10 legs, 309 steps, 61 pull groups, 135 unit rows
-- Move eight courtyard walk points onto solid floor.
--
-- One transaction and one guard over the whole shipped plan (forever/tools/route_guard.py).
-- Compare the stored coordinates so a partial or smaller edit is preserved.
START TRANSACTION;
SET @g_sfk := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`,
  QUOTE(`kind`), `entry`, HEX(ST_AsWKB(POINT(`x`, 0))), HEX(ST_AsWKB(POINT(`y`, 0))), HEX(ST_AsWKB(POINT(`z`, 0))),
  HEX(ST_AsWKB(POINT(`radius`, 0))), `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`,
  QUOTE(`ledge`), IFNULL(HEX(ST_AsWKB(POINT(`stand_leash_yd`, 0))), 'N'), IFNULL(HEX(ST_AsWKB(POINT(`step_off_yd`, 0))),
  'N'), IFNULL(`patrol_wait_s`, 'N'), IFNULL(HEX(ST_AsWKB(POINT(`patrol_clear_yd`, 0))), 'N'), IFNULL(`pull_no_healer`,
  'N'), IFNULL(`rest_hp_pct`, 'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`),
  QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step`
  WHERE `plan` = 'shadowfang_keep') IN ('309:683943954919', '309:689235846611');
SET @g_sfk := @g_sfk = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`,
  `seq`, `idx`, `entry`, HEX(ST_AsWKB(POINT(`x`, 0))), HEX(ST_AsWKB(POINT(`y`, 0))), HEX(ST_AsWKB(POINT(`z`, 0))),
  QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'shadowfang_keep') IN ('135:272214180505');
SET @g_sfk := @g_sfk = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`,
  `item`, `mode`, `pick`, `object`, QUOTE(`name`), QUOTE(`how`), QUOTE(`comment`)), 256))), 0)) FROM
  `ai_dungeon_leg_need`
  WHERE `plan` = 'shadowfang_keep') = '0:0';
SET @g_sfk := @g_sfk = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `map`,
  QUOTE(`cc_priority`), QUOTE(`cc_always`), QUOTE(`kill_first`), QUOTE(`cc_never`), QUOTE(`interrupt_spells`),
  QUOTE(`source`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_plan`
  WHERE `plan` = 'shadowfang_keep') = '1:3179142415';
SET @g_sfk := @g_sfk = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`,
  QUOTE(`name`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_leg`
  WHERE `plan` = 'shadowfang_keep') = '10:16927514508';
INSERT INTO `ai_route_skip` (`file`, `map`, `skipped`) SELECT
  '2026_12_27_01_tortoisebots_plan_shadowfang_keep_yard_floor.sql', 33, @g_sfk = 0
  FROM DUAL ON DUPLICATE KEY UPDATE `skipped` = LEAST(`skipped`, @g_sfk = 0);

SET @sfk_yard_applied := (SELECT COUNT(*) FROM `ai_dungeon_step`
  WHERE `plan` = 'shadowfang_keep' AND `leg` = 4 AND `seq` = 17 AND `x` = -177.0);
SELECT CASE WHEN @g_sfk = 0 THEN 'Shadowfang Keep yard floor: skipped because the route differs'
  WHEN @sfk_yard_applied THEN 'Shadowfang Keep yard floor: already applied'
  ELSE 'Shadowfang Keep yard floor: applying' END AS migration_status;

UPDATE `ai_dungeon_step` SET `x` = -177.0, `z` = 79.76
  WHERE @g_sfk = 1 AND `plan` = 'shadowfang_keep' AND `leg` = 4 AND `seq` IN (17, 18)
    AND `kind` = 'move' AND ABS(`x` - (-177.867)) < 0.01;
UPDATE `ai_dungeon_step` SET `x` = -177.0, `z` = 79.76
  WHERE @g_sfk = 1 AND `plan` = 'shadowfang_keep' AND `leg` = 5 AND `seq` IN (9, 10, 70, 71)
    AND `kind` = 'move' AND ABS(`x` - (-177.867)) < 0.01;
UPDATE `ai_dungeon_step` SET `x` = -177.0, `z` = 79.76
  WHERE @g_sfk = 1 AND `plan` = 'shadowfang_keep' AND `leg` = 6 AND `seq` IN (8, 9)
    AND `kind` = 'move' AND ABS(`x` - (-177.867)) < 0.01;

COMMIT;
