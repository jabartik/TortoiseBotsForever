START TRANSACTION;
SET @g_strat_boss_door := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`,
  `seq`, QUOTE(`kind`), `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED),
  CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`radius` * 1000 + 0.5) AS SIGNED), `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, QUOTE(`ledge`), IFNULL(CAST(FLOOR(`stand_leash_yd` * 1000 +
  0.5) AS SIGNED), 'N'), IFNULL(CAST(FLOOR(`step_off_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(`patrol_wait_s`, 'N'),
  IFNULL(CAST(FLOOR(`patrol_clear_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(`pull_no_healer`, 'N'),
  IFNULL(`rest_hp_pct`, 'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`),
  QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_undead' AND `leg` = 5 AND `seq` IN
  (6,7)) = '2:5046259213';
INSERT INTO `ai_route_skip` (`file`, `map`, `skipped`) SELECT
  '2026_12_26_04_tortoisebots_plan_stratholme_undead_boss_door.sql', 329, @g_strat_boss_door = 0 FROM DUAL ON DUPLICATE
  KEY UPDATE `skipped` = LEAST(`skipped`, @g_strat_boss_door = 0);
SELECT @g_strat_boss_door AS guard_expect_1;

UPDATE `ai_dungeon_step` SET `x` = 4032.7, `y` = -3360.5, `z` = 115.054
WHERE `plan` = 'stratholme_undead' AND `leg` = 5 AND `seq` = 6 AND `kind` = 'move'
  AND @g_strat_boss_door = 1;

UPDATE `ai_dungeon_step` SET `door` = 175796
WHERE `plan` = 'stratholme_undead' AND `leg` = 5 AND `seq` = 7 AND `kind` = 'boss' AND `entry` = 10440
  AND @g_strat_boss_door = 1;

COMMIT;
