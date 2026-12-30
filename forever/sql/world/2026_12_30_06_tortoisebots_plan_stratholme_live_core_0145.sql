-- The old entrance point is inside an exit trigger on ForeverCore 0.1.45. Start in the middle of the hall, 18 yd from both
-- exits: from the landing point (4.7 yd) a step aside in the first fight sent a bot out.
START TRANSACTION;
SET @g_stratholme_live_0145 := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`),
  `leg`, `seq`, QUOTE(`kind`), `entry`, HEX(ST_AsWKB(POINT(`x`, 0))), HEX(ST_AsWKB(POINT(`y`, 0))),
  HEX(ST_AsWKB(POINT(`z`, 0))), HEX(ST_AsWKB(POINT(`radius`, 0))), `item`, `param`, `door`, `vendor`, `vendor_item`,
  `vendor_count`, `object_state`, QUOTE(`ledge`), IFNULL(HEX(ST_AsWKB(POINT(`stand_leash_yd`, 0))), 'N'),
  IFNULL(HEX(ST_AsWKB(POINT(`step_off_yd`, 0))), 'N'), IFNULL(`patrol_wait_s`, 'N'),
  IFNULL(HEX(ST_AsWKB(POINT(`patrol_clear_yd`, 0))), 'N'), IFNULL(`pull_no_healer`, 'N'), IFNULL(`rest_hp_pct`, 'N'),
  IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`), QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_step`
  WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 0) IN ('1:3145002419');
INSERT INTO `ai_route_skip` (`file`, `map`, `skipped`) SELECT
  '2026_12_30_06_tortoisebots_plan_stratholme_live_core_0145.sql', 329, @g_stratholme_live_0145 = 0 FROM DUAL
  ON DUPLICATE KEY UPDATE `skipped` = LEAST(`skipped`, @g_stratholme_live_0145 = 0);
SELECT @g_stratholme_live_0145 AS guard_expect_1;

UPDATE `ai_dungeon_step` SET `x` = 3400, `y` = -3379, `z` = 142.7
  WHERE @g_stratholme_live_0145 = 1 AND `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 0;
COMMIT;
