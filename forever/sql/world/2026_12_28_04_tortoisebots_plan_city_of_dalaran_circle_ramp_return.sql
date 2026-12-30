-- city_of_dalaran: map 2959, 8 legs, 175 steps, 34 pull groups, 137 unit rows
-- From below the bridge, the old firing stand sends the party's walk across the sewer channel.
START TRANSACTION;
SET @g_dal_circle_ramp := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`,
  `seq`, QUOTE(`kind`), `entry`, HEX(ST_AsWKB(POINT(`x`, 0))), HEX(ST_AsWKB(POINT(`y`, 0))), HEX(ST_AsWKB(POINT(`z`,
  0))), HEX(ST_AsWKB(POINT(`radius`, 0))), `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`,
  `object_state`, QUOTE(`ledge`), IFNULL(HEX(ST_AsWKB(POINT(`stand_leash_yd`, 0))), 'N'),
  IFNULL(HEX(ST_AsWKB(POINT(`step_off_yd`, 0))), 'N'), IFNULL(`patrol_wait_s`, 'N'),
  IFNULL(HEX(ST_AsWKB(POINT(`patrol_clear_yd`, 0))), 'N'), IFNULL(`pull_no_healer`, 'N'), IFNULL(`rest_hp_pct`, 'N'),
  IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`), QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_step`
  WHERE `plan` = 'city_of_dalaran' AND `leg` = 1 AND `seq` = 18) IN ('1:2261708843');
INSERT INTO `ai_route_skip` (`file`, `map`, `skipped`) SELECT
  '2026_12_28_04_tortoisebots_plan_city_of_dalaran_circle_ramp_return.sql', 2959, @g_dal_circle_ramp = 0
  FROM DUAL ON DUPLICATE KEY UPDATE `skipped` = LEAST(`skipped`, @g_dal_circle_ramp = 0);
SELECT @g_dal_circle_ramp AS guard_expect_1;

UPDATE `ai_dungeon_step`
SET `x` = 226.289, `y` = 183.378, `z` = 60.250, `comment` = 'Circle first firing stand on the dry ramp'
WHERE @g_dal_circle_ramp = 1 AND `plan` = 'city_of_dalaran' AND `leg` = 1 AND `seq` = 18;
COMMIT;
