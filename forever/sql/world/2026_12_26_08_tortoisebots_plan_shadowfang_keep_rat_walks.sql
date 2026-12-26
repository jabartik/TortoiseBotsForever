-- shadowfang_keep: map 33, 10 legs, 309 steps, 61 pull groups, 135 unit rows
-- The level 1 rats on these steps do not fight back.

START TRANSACTION;
SET @g_sfk_rat_walks := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`,
  `seq`, QUOTE(`kind`), `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED),
  CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`radius` * 1000 + 0.5) AS SIGNED), `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, QUOTE(`ledge`), IFNULL(CAST(FLOOR(`stand_leash_yd` * 1000 +
  0.5) AS SIGNED), 'N'), IFNULL(CAST(FLOOR(`step_off_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(`patrol_wait_s`, 'N'),
  IFNULL(CAST(FLOOR(`patrol_clear_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(`pull_no_healer`, 'N'),
  IFNULL(`rest_hp_pct`, 'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`),
  QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step` WHERE `plan` = 'shadowfang_keep' AND `leg` = 0 AND `seq` = 1) =
  '1:3358709465';
SET @g_sfk_rat_walks := @g_sfk_rat_walks = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, `seq`, `idx`, `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS
  SIGNED), CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM
  `ai_dungeon_step_unit` WHERE `plan` = 'shadowfang_keep' AND `leg` = 0 AND `seq` = 1) = '1:2091195692';
SET @g_sfk_rat_walks := @g_sfk_rat_walks = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, `seq`, QUOTE(`kind`), `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 +
  0.5) AS SIGNED), CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`radius` * 1000 + 0.5) AS SIGNED), `item`,
  `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, QUOTE(`ledge`),
  IFNULL(CAST(FLOOR(`stand_leash_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(CAST(FLOOR(`step_off_yd` * 1000 + 0.5) AS
  SIGNED), 'N'), IFNULL(`patrol_wait_s`, 'N'), IFNULL(CAST(FLOOR(`patrol_clear_yd` * 1000 + 0.5) AS SIGNED), 'N'),
  IFNULL(`pull_no_healer`, 'N'), IFNULL(`rest_hp_pct`, 'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`,
  `timeout_s`, QUOTE(`entries`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step` WHERE `plan` = 'shadowfang_keep'
  AND `leg` = 3 AND `seq` = 1) = '1:3582021694';
SET @g_sfk_rat_walks := @g_sfk_rat_walks = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, `seq`, `idx`, `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS
  SIGNED), CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM
  `ai_dungeon_step_unit` WHERE `plan` = 'shadowfang_keep' AND `leg` = 3 AND `seq` = 1) = '1:282192137';
SET @g_sfk_rat_walks := @g_sfk_rat_walks = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, `seq`, QUOTE(`kind`), `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 +
  0.5) AS SIGNED), CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`radius` * 1000 + 0.5) AS SIGNED), `item`,
  `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, QUOTE(`ledge`),
  IFNULL(CAST(FLOOR(`stand_leash_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(CAST(FLOOR(`step_off_yd` * 1000 + 0.5) AS
  SIGNED), 'N'), IFNULL(`patrol_wait_s`, 'N'), IFNULL(CAST(FLOOR(`patrol_clear_yd` * 1000 + 0.5) AS SIGNED), 'N'),
  IFNULL(`pull_no_healer`, 'N'), IFNULL(`rest_hp_pct`, 'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`,
  `timeout_s`, QUOTE(`entries`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step` WHERE `plan` = 'shadowfang_keep'
  AND `leg` = 7 AND `seq` = 4) = '1:3278608201';
SET @g_sfk_rat_walks := @g_sfk_rat_walks = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, `seq`, `idx`, `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS
  SIGNED), CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM
  `ai_dungeon_step_unit` WHERE `plan` = 'shadowfang_keep' AND `leg` = 7 AND `seq` = 4) = '1:1980476858';
INSERT INTO `ai_route_skip` (`file`, `map`, `skipped`) SELECT
  '2026_12_26_08_tortoisebots_plan_shadowfang_keep_rat_walks.sql', 33, @g_sfk_rat_walks = 0 FROM DUAL ON DUPLICATE KEY
  UPDATE `skipped` = LEAST(`skipped`, @g_sfk_rat_walks = 0);
SELECT @g_sfk_rat_walks AS guard_expect_1;

UPDATE `ai_dungeon_step` SET `kind` = 'move', `radius` = 0, `entries` = '', `comment` = 'walk past the rat'
WHERE `plan` = 'shadowfang_keep' AND `leg` = 0 AND `seq` = 1 AND @g_sfk_rat_walks = 1;
DELETE FROM `ai_dungeon_step_unit`
WHERE `plan` = 'shadowfang_keep' AND `leg` = 0 AND `seq` = 1 AND @g_sfk_rat_walks = 1;

UPDATE `ai_dungeon_step` SET `kind` = 'move', `radius` = 0, `entries` = '', `comment` = 'walk past the rat'
WHERE `plan` = 'shadowfang_keep' AND `leg` = 3 AND `seq` = 1 AND @g_sfk_rat_walks = 1;
DELETE FROM `ai_dungeon_step_unit`
WHERE `plan` = 'shadowfang_keep' AND `leg` = 3 AND `seq` = 1 AND @g_sfk_rat_walks = 1;

UPDATE `ai_dungeon_step` SET `kind` = 'move', `radius` = 0, `entries` = '', `comment` = 'walk past the rat'
WHERE `plan` = 'shadowfang_keep' AND `leg` = 7 AND `seq` = 4 AND @g_sfk_rat_walks = 1;
DELETE FROM `ai_dungeon_step_unit`
WHERE `plan` = 'shadowfang_keep' AND `leg` = 7 AND `seq` = 4 AND @g_sfk_rat_walks = 1;

COMMIT;
