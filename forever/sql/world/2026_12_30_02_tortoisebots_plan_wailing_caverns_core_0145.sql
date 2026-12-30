-- wailing_caverns: map 43, 31 legs, 303 steps, 86 pull groups, 195 unit rows
START TRANSACTION;
SET @g_wc_core_0145 := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`,
  QUOTE(`kind`), `entry`, HEX(ST_AsWKB(POINT(`x`, 0))), HEX(ST_AsWKB(POINT(`y`, 0))), HEX(ST_AsWKB(POINT(`z`, 0))),
  HEX(ST_AsWKB(POINT(`radius`, 0))), `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`,
  QUOTE(`ledge`), IFNULL(HEX(ST_AsWKB(POINT(`stand_leash_yd`, 0))), 'N'), IFNULL(HEX(ST_AsWKB(POINT(`step_off_yd`, 0))),
  'N'), IFNULL(`patrol_wait_s`, 'N'), IFNULL(HEX(ST_AsWKB(POINT(`patrol_clear_yd`, 0))), 'N'), IFNULL(`pull_no_healer`,
  'N'), IFNULL(`rest_hp_pct`, 'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`),
  QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step`
  WHERE `plan` = 'wailing_caverns' AND `leg` IN (4,5,8,10)) IN ('45:115528956159');
SET @g_wc_core_0145 := @g_wc_core_0145 = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, `seq`, `idx`, `entry`, HEX(ST_AsWKB(POINT(`x`, 0))), HEX(ST_AsWKB(POINT(`y`, 0))),
  HEX(ST_AsWKB(POINT(`z`, 0))), QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'wailing_caverns' AND `leg` IN (4,5,8,10)) IN ('84:201929421209');
INSERT INTO `ai_route_skip` (`file`, `map`, `skipped`) SELECT
  '2026_12_30_02_tortoisebots_plan_wailing_caverns_core_0145.sql', 43, @g_wc_core_0145 = 0 FROM DUAL
  ON DUPLICATE KEY UPDATE `skipped` = LEAST(`skipped`, @g_wc_core_0145 = 0);
SELECT @g_wc_core_0145 AS guard_expect_1;

-- The creature is gone, but the point still leads the party up the ramp to the next pull.
DELETE FROM `ai_dungeon_step_unit`
  WHERE @g_wc_core_0145 = 1 AND `plan` = 'wailing_caverns' AND `leg` = 4 AND `seq` = 4 AND `idx` = 0;
UPDATE `ai_dungeon_step` SET `kind` = 'move', `entries` = '', `radius` = 0, `comment` = 'Walk up the ramp'
  WHERE @g_wc_core_0145 = 1 AND `plan` = 'wailing_caverns' AND `leg` = 4 AND `seq` = 4;

-- Both pool entries use the same lane. Catch the patrol before its lane reaches the next pack.
UPDATE `ai_dungeon_step` SET `entries` = '5755,5048', `radius` = 15, `patrol_wait_s` = 150
  WHERE @g_wc_core_0145 = 1 AND `plan` = 'wailing_caverns' AND `leg` = 4 AND `seq` = 12;
UPDATE `ai_dungeon_step_unit` SET `entry` = 5755, `x` = 69.82, `y` = 425.52, `z` = -63.96, `role` = 'patrol'
  WHERE @g_wc_core_0145 = 1 AND `plan` = 'wailing_caverns' AND `leg` = 4 AND `seq` = 12 AND `idx` = 0;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'wailing_caverns', 4, 12, 1, 5048, 69.82, 425.52, -63.96, 'patrol', ''
  FROM DUAL WHERE @g_wc_core_0145 = 1;

-- This patrol still passes the old pack, then runs down to the packs below it.
UPDATE `ai_dungeon_step_unit` SET `x` = -31.93, `y` = 468.22, `z` = -54.1, `role` = 'patrol'
  WHERE @g_wc_core_0145 = 1 AND `plan` = 'wailing_caverns' AND `leg` = 5 AND `seq` = 2 AND `idx` = 2;
UPDATE `ai_dungeon_step` SET `patrol_wait_s` = 120
  WHERE @g_wc_core_0145 = 1 AND `plan` = 'wailing_caverns' AND `leg` = 5 AND `seq` = 2;

UPDATE `ai_dungeon_step_unit` SET `x` = -79.3177, `y` = 471.603, `z` = -67.0018
  WHERE @g_wc_core_0145 = 1 AND `plan` = 'wailing_caverns' AND `leg` = 5 AND `seq` = 6 AND `idx` = 1;
-- Wait where the patrol passes this pack, between the packs uphill and downhill from it.
UPDATE `ai_dungeon_step_unit` SET `x` = -47.66, `y` = 464.62, `z` = -56.26, `role` = 'patrol'
  WHERE @g_wc_core_0145 = 1 AND `plan` = 'wailing_caverns' AND `leg` = 5 AND `seq` = 6 AND `idx` = 2;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'wailing_caverns', 5, 6, 3, 5048, -47.66, 464.62, -56.26, 'patrol', ''
  FROM DUAL WHERE @g_wc_core_0145 = 1;
UPDATE `ai_dungeon_step` SET `patrol_wait_s` = 140
  WHERE @g_wc_core_0145 = 1 AND `plan` = 'wailing_caverns' AND `leg` = 5 AND `seq` = 6;

-- The moved shambler stays with this pack. Its other shambler patrols through several branches.
UPDATE `ai_dungeon_step_unit` SET `x` = -174.16, `y` = -81.31, `z` = -67.74
  WHERE @g_wc_core_0145 = 1 AND `plan` = 'wailing_caverns' AND `leg` = 8 AND `seq` = 2 AND `idx` = 2;
UPDATE `ai_dungeon_step` SET `patrol_wait_s` = 390
  WHERE @g_wc_core_0145 = 1 AND `plan` = 'wailing_caverns' AND `leg` = 8 AND `seq` = 2;

-- Both pool entries start near the old pull point before roaming past the next packs.
UPDATE `ai_dungeon_step` SET `entries` = '5056,5756', `patrol_wait_s` = 180
  WHERE @g_wc_core_0145 = 1 AND `plan` = 'wailing_caverns' AND `leg` = 10 AND `seq` = 7;
UPDATE `ai_dungeon_step_unit` SET `entry` = 5056, `x` = -313.099, `y` = -133.106, `z` = -62.0527, `role` = 'patrol'
  WHERE @g_wc_core_0145 = 1 AND `plan` = 'wailing_caverns' AND `leg` = 10 AND `seq` = 7 AND `idx` = 0;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'wailing_caverns', 10, 7, 1, 5756, -313.099, -133.106, -62.0527, 'patrol', ''
  FROM DUAL WHERE @g_wc_core_0145 = 1;

COMMIT;
