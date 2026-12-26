-- gnomeregan: map 90, 5 legs, 184 steps, 81 pull groups, 168 unit rows
-- The guard checks every step and unit row before either split.

START TRANSACTION;
SET @g_gnome_patrols := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`,
  `seq`, QUOTE(`kind`), `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED),
  CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`radius` * 1000 + 0.5) AS SIGNED), `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, QUOTE(`ledge`), IFNULL(CAST(FLOOR(`stand_leash_yd` * 1000 +
  0.5) AS SIGNED), 'N'), IFNULL(CAST(FLOOR(`step_off_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(`patrol_wait_s`, 'N'),
  IFNULL(CAST(FLOOR(`patrol_clear_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(`pull_no_healer`, 'N'),
  IFNULL(`rest_hp_pct`, 'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`),
  QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step` WHERE `plan` = 'gnomeregan') = '182:378907230993';
SET @g_gnome_patrols := @g_gnome_patrols = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, `seq`, `idx`, `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5)
  AS SIGNED), CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM
  `ai_dungeon_step_unit` WHERE `plan` = 'gnomeregan') = '168:349181433859';
INSERT INTO `ai_route_skip` (`file`, `map`, `skipped`) SELECT
  '2026_12_26_02_tortoisebots_plan_gnomeregan_patrol_splits.sql', 90, @g_gnome_patrols = 0 FROM DUAL ON DUPLICATE KEY
  UPDATE `skipped` = LEAST(`skipped`, @g_gnome_patrols = 0);
SELECT @g_gnome_patrols AS guard_expect_1;

-- Work from the later pull to the earlier one so both splits use the original row numbers.
-- Use a temporary range to avoid primary key collisions while shifting rows.
UPDATE `ai_dungeon_step` SET `seq` = `seq` + 10000
WHERE `plan` = 'gnomeregan' AND `leg` = 1 AND `seq` BETWEEN 12 AND 44 AND @g_gnome_patrols = 1;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 9999
WHERE `plan` = 'gnomeregan' AND `leg` = 1 AND `seq` BETWEEN 10012 AND 10044 AND @g_gnome_patrols = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 10000
WHERE `plan` = 'gnomeregan' AND `leg` = 1 AND `seq` BETWEEN 12 AND 44 AND @g_gnome_patrols = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 9999
WHERE `plan` = 'gnomeregan' AND `leg` = 1 AND `seq` BETWEEN 10012 AND 10044 AND @g_gnome_patrols = 1;
INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`x`,`y`,`z`,`radius`,`entries`,`comment`,`patrol_wait_s`)
SELECT 'gnomeregan', 1, 12, 'pull', -446.458, 229.621, -207.906, 8, '6233', 'patrol after group 7', 148
FROM DUAL WHERE @g_gnome_patrols = 1;
UPDATE `ai_dungeon_step_unit` SET `idx` = 0, `seq` = 12, `role` = 'patrol'
WHERE `plan` = 'gnomeregan' AND `leg` = 1 AND `seq` = 11 AND `idx` = 0 AND @g_gnome_patrols = 1;
UPDATE `ai_dungeon_step_unit` SET `idx` = 0
WHERE `plan` = 'gnomeregan' AND `leg` = 1 AND `seq` = 11 AND `idx` = 1 AND @g_gnome_patrols = 1;
UPDATE `ai_dungeon_step_unit` SET `idx` = 1
WHERE `plan` = 'gnomeregan' AND `leg` = 1 AND `seq` = 11 AND `idx` = 2 AND @g_gnome_patrols = 1;

UPDATE `ai_dungeon_step` SET `seq` = `seq` + 10000
WHERE `plan` = 'gnomeregan' AND `leg` = 1 AND `seq` BETWEEN 8 AND 45 AND @g_gnome_patrols = 1;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 9999
WHERE `plan` = 'gnomeregan' AND `leg` = 1 AND `seq` BETWEEN 10008 AND 10045 AND @g_gnome_patrols = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 10000
WHERE `plan` = 'gnomeregan' AND `leg` = 1 AND `seq` BETWEEN 8 AND 45 AND @g_gnome_patrols = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 9999
WHERE `plan` = 'gnomeregan' AND `leg` = 1 AND `seq` BETWEEN 10008 AND 10045 AND @g_gnome_patrols = 1;
INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`x`,`y`,`z`,`radius`,`entries`,`comment`,`patrol_wait_s`)
SELECT 'gnomeregan', 1, 8, 'pull', -428.941, 240.286, -211.544, 12, '6233', 'patrol after group 5', 192
FROM DUAL WHERE @g_gnome_patrols = 1;
UPDATE `ai_dungeon_step_unit` SET `idx` = 0, `seq` = 8, `role` = 'patrol'
WHERE `plan` = 'gnomeregan' AND `leg` = 1 AND `seq` = 7 AND `idx` = 0 AND @g_gnome_patrols = 1;
UPDATE `ai_dungeon_step_unit` SET `idx` = 1, `seq` = 8, `role` = 'patrol'
WHERE `plan` = 'gnomeregan' AND `leg` = 1 AND `seq` = 7 AND `idx` = 2 AND @g_gnome_patrols = 1;
UPDATE `ai_dungeon_step_unit` SET `idx` = 0
WHERE `plan` = 'gnomeregan' AND `leg` = 1 AND `seq` = 7 AND `idx` = 1 AND @g_gnome_patrols = 1;
UPDATE `ai_dungeon_step` SET `entries` = '6223'
WHERE `plan` = 'gnomeregan' AND `leg` = 1 AND `seq` = 7 AND @g_gnome_patrols = 1;
COMMIT;
