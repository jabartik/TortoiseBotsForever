-- gnomeregan: map 90, 5 legs, 184 steps, 81 pull groups, 169 unit rows
START TRANSACTION;
SET @g_gnomer_core_0145 := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`,
  `seq`, QUOTE(`kind`), `entry`, HEX(ST_AsWKB(POINT(`x`, 0))), HEX(ST_AsWKB(POINT(`y`, 0))), HEX(ST_AsWKB(POINT(`z`,
  0))), HEX(ST_AsWKB(POINT(`radius`, 0))), `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`,
  `object_state`, QUOTE(`ledge`), IFNULL(HEX(ST_AsWKB(POINT(`stand_leash_yd`, 0))), 'N'),
  IFNULL(HEX(ST_AsWKB(POINT(`step_off_yd`, 0))), 'N'), IFNULL(`patrol_wait_s`, 'N'),
  IFNULL(HEX(ST_AsWKB(POINT(`patrol_clear_yd`, 0))), 'N'), IFNULL(`pull_no_healer`, 'N'), IFNULL(`rest_hp_pct`, 'N'),
  IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`), QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_step`
  WHERE `plan` = 'gnomeregan' AND `leg` IN (0,2)) IN ('77:175853667682');
SET @g_gnomer_core_0145 := @g_gnomer_core_0145 = 1 AND (SELECT CONCAT(COUNT(*), ':',
  COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`, `idx`, `entry`, HEX(ST_AsWKB(POINT(`x`, 0))),
  HEX(ST_AsWKB(POINT(`y`, 0))), HEX(ST_AsWKB(POINT(`z`, 0))), QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM
  `ai_dungeon_step_unit`
  WHERE `plan` = 'gnomeregan' AND `leg` IN (0,2)) IN ('50:116015692648');
INSERT INTO `ai_route_skip` (`file`, `map`, `skipped`) SELECT
  '2026_12_30_01_tortoisebots_plan_gnomeregan_core_0145.sql', 90, @g_gnomer_core_0145 = 0 FROM DUAL
  ON DUPLICATE KEY UPDATE `skipped` = LEAST(`skipped`, @g_gnomer_core_0145 = 0);
SELECT @g_gnomer_core_0145 AS guard_expect_1;

-- Wait on the boss's lane near the old fight point after clearing the hall.
UPDATE `ai_dungeon_step` SET `x` = -440.01, `y` = 40.46, `z` = -208.53, `timeout_s` = 250
  WHERE @g_gnomer_core_0145 = 1 AND `plan` = 'gnomeregan' AND `leg` = 0 AND `seq` = 38;
UPDATE `ai_dungeon_step_unit` SET `x` = -471.277, `y` = 47.9361, `z` = -208.061
  WHERE @g_gnomer_core_0145 = 1 AND `plan` = 'gnomeregan' AND `leg` = 0 AND `seq` = 38 AND `idx` = 0;

-- The pool's walker still reaches the near end of the hall, before the next pack.
UPDATE `ai_dungeon_step` SET `entries` = '6226,6227', `patrol_wait_s` = 150
  WHERE @g_gnomer_core_0145 = 1 AND `plan` = 'gnomeregan' AND `leg` = 2 AND `seq` = 28;
UPDATE `ai_dungeon_step_unit` SET `x` = -894.059, `y` = 405.467, `z` = -272.559, `role` = 'patrol'
  WHERE @g_gnomer_core_0145 = 1 AND `plan` = 'gnomeregan' AND `leg` = 2 AND `seq` = 28 AND `idx` = 0;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'gnomeregan', 2, 28, 1, 6227, -894.059, 405.467, -272.559, 'patrol', ''
  FROM DUAL WHERE @g_gnomer_core_0145 = 1;

COMMIT;
