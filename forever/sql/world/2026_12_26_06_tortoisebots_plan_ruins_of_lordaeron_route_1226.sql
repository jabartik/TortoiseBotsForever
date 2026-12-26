-- ruins_of_lordaeron: map 2999, 5 legs, 183 steps, 141 pull groups, 259 unit rows

START TRANSACTION;
SET @g_ruins_of_lordaeron := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`,
  `seq`, QUOTE(`kind`), `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED),
  CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`radius` * 1000 + 0.5) AS SIGNED), `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, QUOTE(`ledge`), IFNULL(CAST(FLOOR(`stand_leash_yd` * 1000 +
  0.5) AS SIGNED), 'N'), IFNULL(CAST(FLOOR(`step_off_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(`patrol_wait_s`, 'N'),
  IFNULL(CAST(FLOOR(`patrol_clear_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(`pull_no_healer`, 'N'),
  IFNULL(`rest_hp_pct`, 'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`),
  QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step` WHERE `plan` = 'ruins_of_lordaeron') = '183:403314524225';
SET @g_ruins_of_lordaeron := @g_ruins_of_lordaeron = 1 AND (SELECT CONCAT(COUNT(*), ':',
  COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`, `idx`, `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS
  SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), QUOTE(`role`),
  QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step_unit` WHERE `plan` = 'ruins_of_lordaeron') = '259:576655393386';
INSERT INTO `ai_route_skip` (`file`, `map`, `skipped`) SELECT
  '2026_12_26_06_tortoisebots_plan_ruins_of_lordaeron_route_1226.sql', 2999, @g_ruins_of_lordaeron = 0 FROM DUAL ON
  DUPLICATE KEY UPDATE `skipped` = LEAST(`skipped`, @g_ruins_of_lordaeron = 0);
SELECT @g_ruins_of_lordaeron AS guard_expect_1;

UPDATE `ai_dungeon_step` SET `radius` = 6
  WHERE `plan` = 'ruins_of_lordaeron' AND `leg` = 1 AND `seq` = 7 AND @g_ruins_of_lordaeron = 1;
UPDATE `ai_dungeon_step` SET `radius` = 39
  WHERE `plan` = 'ruins_of_lordaeron' AND `leg` = 1 AND `seq` = 8 AND @g_ruins_of_lordaeron = 1;
COMMIT;
