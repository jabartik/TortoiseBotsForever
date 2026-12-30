-- the_drowned_city: map 2970, 5 legs, 160 steps, 59 pull groups, 209 unit rows
-- The partial path to group 7 climbs from the ramp foot to the deck above the party.
-- Use the last lower-floor point on that path as the firing stand.
START TRANSACTION;

SET @drc_lower_stand := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`,
  `seq`, QUOTE(`kind`), `entry`, HEX(ST_AsWKB(POINT(`x`, 0))), HEX(ST_AsWKB(POINT(`y`, 0))), HEX(ST_AsWKB(POINT(`z`,
  0))), HEX(ST_AsWKB(POINT(`radius`, 0))), `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`,
  `object_state`, QUOTE(`ledge`), IFNULL(HEX(ST_AsWKB(POINT(`stand_leash_yd`, 0))), 'N'),
  IFNULL(HEX(ST_AsWKB(POINT(`step_off_yd`, 0))), 'N'), IFNULL(`patrol_wait_s`, 'N'),
  IFNULL(HEX(ST_AsWKB(POINT(`patrol_clear_yd`, 0))), 'N'), IFNULL(`pull_no_healer`, 'N'), IFNULL(`rest_hp_pct`, 'N'),
  IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`), QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_step`
  WHERE `plan` = 'the_drowned_city' AND `leg` = 2) IN ('44:88796162694');
SET @drc_lower_stand := @drc_lower_stand = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, `seq`, `idx`, `entry`, HEX(ST_AsWKB(POINT(`x`, 0))), HEX(ST_AsWKB(POINT(`y`, 0))),
  HEX(ST_AsWKB(POINT(`z`, 0))), QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'the_drowned_city' AND `leg` = 2) IN ('52:115846217239');
INSERT INTO `ai_route_skip` (`file`, `map`, `skipped`) SELECT
  '2026_12_28_01_tortoisebots_plan_the_drowned_city_lower_stand.sql', 2970, @drc_lower_stand = 0
  FROM DUAL ON DUPLICATE KEY UPDATE `skipped` = LEAST(`skipped`, @drc_lower_stand = 0);
SELECT @drc_lower_stand AS guard_expect_1;

UPDATE `ai_dungeon_step` SET `seq` = `seq` + 100
  WHERE @drc_lower_stand = 1 AND `plan` = 'the_drowned_city' AND `leg` = 2 AND `seq` BETWEEN 37 AND 43;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 100
  WHERE @drc_lower_stand = 1 AND `plan` = 'the_drowned_city' AND `leg` = 2 AND `seq` BETWEEN 37 AND 43;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 99
  WHERE @drc_lower_stand = 1 AND `plan` = 'the_drowned_city' AND `leg` = 2 AND `seq` BETWEEN 137 AND 143;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 99
  WHERE @drc_lower_stand = 1 AND `plan` = 'the_drowned_city' AND `leg` = 2 AND `seq` BETWEEN 137 AND 143;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `comment`)
  SELECT 'the_drowned_city', 2, 37, 'move', -13078.93, 2666.67, -29.42, 'via: group 7 lower stand'
  FROM DUAL WHERE @drc_lower_stand = 1;
UPDATE `ai_dungeon_step` SET `flags` = 16785408, `step_off_yd` = 4.0
  WHERE @drc_lower_stand = 1 AND `plan` = 'the_drowned_city' AND `leg` = 2 AND `seq` = 38;

COMMIT;
