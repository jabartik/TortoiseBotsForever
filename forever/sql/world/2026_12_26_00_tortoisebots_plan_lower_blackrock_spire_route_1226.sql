START TRANSACTION;
SET @g_lbrs_pit := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`,
  QUOTE(`kind`), `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`z` *
  1000 + 0.5) AS SIGNED), CAST(FLOOR(`radius` * 1000 + 0.5) AS SIGNED), `item`, `param`, `door`, `vendor`, `vendor_item`,
  `vendor_count`, `object_state`, QUOTE(`ledge`), IFNULL(CAST(FLOOR(`stand_leash_yd` * 1000 + 0.5) AS SIGNED), 'N'),
  IFNULL(CAST(FLOOR(`step_off_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(`patrol_wait_s`, 'N'),
  IFNULL(CAST(FLOOR(`patrol_clear_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(`pull_no_healer`, 'N'), IFNULL(`rest_hp_pct`,
  'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`), QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_step` WHERE `plan` = 'lower_blackrock_spire') = '535:1129230390650';
SET @g_lbrs_pit := @g_lbrs_pit = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`),
  `leg`, `seq`, `idx`, `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED),
  CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step_unit` WHERE
  `plan` = 'lower_blackrock_spire') = '348:774358779876';
INSERT INTO `ai_route_skip` (`file`, `map`, `skipped`) SELECT
  '2026_12_26_00_tortoisebots_plan_lower_blackrock_spire_route_1226.sql', 229, @g_lbrs_pit = 0 FROM DUAL
  ON DUPLICATE KEY UPDATE `skipped` = LEAST(`skipped`, @g_lbrs_pit = 0);
SELECT @g_lbrs_pit AS guard_expect_1;
UPDATE `ai_dungeon_step` SET `flags` = 0, `param` = 0, `step_off_yd` = NULL
  WHERE @g_lbrs_pit = 1 AND `plan` = 'lower_blackrock_spire' AND `leg` = 1 AND `seq` = 7;
COMMIT;
