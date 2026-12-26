-- dire_maul_east: map 429, 4 legs, 381 steps, 95 pull groups, 304 unit rows

START TRANSACTION;
SET @g_dire_maul_east := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`,
  `seq`, QUOTE(`kind`), `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED),
  CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`radius` * 1000 + 0.5) AS SIGNED), `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, QUOTE(`ledge`), IFNULL(CAST(FLOOR(`stand_leash_yd` * 1000 +
  0.5) AS SIGNED), 'N'), IFNULL(CAST(FLOOR(`step_off_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(`patrol_wait_s`, 'N'),
  IFNULL(CAST(FLOOR(`patrol_clear_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(`pull_no_healer`, 'N'),
  IFNULL(`rest_hp_pct`, 'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`),
  QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_east') = '380:794329595063';
SET @g_dire_maul_east := @g_dire_maul_east = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, `seq`, `idx`, `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS
  SIGNED), CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM
  `ai_dungeon_step_unit` WHERE `plan` = 'dire_maul_east') = '304:616774780645';
INSERT INTO `ai_route_skip` (`file`, `map`, `skipped`) SELECT
  '2026_12_26_05_tortoisebots_plan_dire_maul_east_route_1226.sql', 429, @g_dire_maul_east = 0 FROM DUAL ON DUPLICATE
  KEY UPDATE `skipped` = LEAST(`skipped`, @g_dire_maul_east = 0);
SELECT @g_dire_maul_east AS guard_expect_1;

-- Use a temporary range to avoid primary key collisions while shifting rows.
UPDATE `ai_dungeon_step` SET `seq` = `seq` + 10000
WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` BETWEEN 59 AND 198 AND @g_dire_maul_east = 1;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 9999
WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` BETWEEN 10059 AND 10198 AND @g_dire_maul_east = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 10000
WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` BETWEEN 59 AND 198 AND @g_dire_maul_east = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 9999
WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` BETWEEN 10059 AND 10198 AND @g_dire_maul_east = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `radius`,
                              `entries`, `comment`, `patrol_wait_s`)
SELECT 'dire_maul_east', 0, 59, 'pull', -46.639, -347.672, -4.053, 13,
       '11464,11462', 'Reach try: tangler patrol and its two treants', 141
FROM DUAL WHERE @g_dire_maul_east = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 59, `idx` = 0
WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 58 AND `idx` = 1 AND @g_dire_maul_east = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 59, `idx` = 1
WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 58 AND `idx` = 2 AND @g_dire_maul_east = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 59, `idx` = 2
WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 58 AND `idx` = 3 AND @g_dire_maul_east = 1;
UPDATE `ai_dungeon_step` SET `entries` = '13196', `comment` = 'Reach try: phase lasher on its own'
WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 58 AND @g_dire_maul_east = 1;
COMMIT;
