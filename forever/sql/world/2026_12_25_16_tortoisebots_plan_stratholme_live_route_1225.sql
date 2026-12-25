-- stratholme_live: map 329, 3 legs, 260 steps, 59 pull groups, 212 unit rows
START TRANSACTION;
SET @g_stratholme_live := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `map`, QUOTE(`cc_priority`), QUOTE(`cc_always`), QUOTE(`kill_first`), QUOTE(`cc_never`), QUOTE(`interrupt_spells`), QUOTE(`source`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_plan` WHERE `plan` = 'stratholme_live') = '1:1279186403';
SET @g_stratholme_live := @g_stratholme_live = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`, QUOTE(`kind`), `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`radius` * 1000 + 0.5) AS SIGNED), `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, QUOTE(`ledge`), IFNULL(CAST(FLOOR(`stand_leash_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(CAST(FLOOR(`step_off_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(`patrol_wait_s`, 'N'), IFNULL(CAST(FLOOR(`patrol_clear_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(`pull_no_healer`, 'N'), IFNULL(`rest_hp_pct`, 'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live') = '254:524741934057';
SET @g_stratholme_live := @g_stratholme_live = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`, `idx`, `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live') = '212:462111359791';
INSERT INTO `ai_route_skip` (`file`, `map`, `skipped`) SELECT '2026_12_25_16_tortoisebots_plan_stratholme_live_route_1225.sql', 329, @g_stratholme_live = 0 FROM DUAL ON DUPLICATE KEY UPDATE `skipped` = LEAST(`skipped`, @g_stratholme_live = 0);
SELECT @g_stratholme_live AS guard_expect_1;

UPDATE `ai_dungeon_plan` SET `kill_first` = '10390,10423,10421,10420,11032'
WHERE @g_stratholme_live = 1 AND `plan` = 'stratholme_live';

DELETE FROM `ai_dungeon_step_unit` WHERE @g_stratholme_live = 1 AND `plan` = 'stratholme_live' AND `leg` = 0;
DELETE FROM `ai_dungeon_step` WHERE @g_stratholme_live = 1 AND `plan` = 'stratholme_live' AND `leg` = 0;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 0, 'move', 0, 3392.8, -3364.4, 143, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'r13: start at the instance entrance (safe loc 1102217); the old point 3426.92 -3382.65 sat in pull group 0'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 1, 'pull', 0, 3431.06, -3379.66, 141.29, 11.8, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '10391,10390', 'pull group 0'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 2, 'move', 0, 3426, -3387, 142.029, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 3, 'rest', 0, 3426, -3387, 142.029, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 4, 'move', 0, 3431, -3379.3, 141.3, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 5, 'pull', 0, 3454.696, -3389.709, 140.701, 10.2, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 67117056, 0, '10381,10382,10390,10391', 'pull group 1; stand pull'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 6, 'move', 0, 3426, -3387, 142.029, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 7, 'rest', 0, 3426, -3387, 142.029, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 8, 'move', 0, 3426, -3387, 142.029, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 9, 'pull', 0, 3429.68, -3378.7, 141.315, 8, 0, 12, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10405', 'patrol ghoul south (20053676): stand pull, centre on its loop node 9.1 yd from the stand (path 800536760)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 10, 'wait_clear', 0, 3426, -3387, 142.029, 8, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 152, '', 'wait for the patroller 20053676 (path 800536760): its stand pull goes out within a loop; the wait holds up to 152 s'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 11, 'move', 0, 3451, -3388, 140.892, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 12, 'rest', 0, 3451, -3388, 140.892, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 13, 'move', 0, 3451.107, -3389.766, 140.913, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 14, 'move', 0, 3451.107, -3389.766, 140.913, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 15, 'pull', 0, 3459.71, -3384.54, 138.997, 8, 0, 12, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10405', 'patrol ghoul loop (20053650): stand pull, centre on its loop node 10.1 yd from the stand (path 800536500)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 16, 'wait_clear', 0, 3451.107, -3389.766, 140.913, 8, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 228, '', 'wait for the patroller 20053650 (path 800536500): its stand pull goes out within a loop; the wait holds up to 228 s'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 17, 'rest', 0, 3451.107, -3389.766, 140.913, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 18, 'move', 0, 3451, -3388, 140.892, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 19, 'pull', 0, 3481.259, -3374.317, 135.432, 11.7, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10382,10390,10391', 'pull group 2; stand pull'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 20, 'move', 0, 3479, -3396, 138.518, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 21, 'rest', 0, 3479, -3396, 138.518, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 22, 'move', 0, 3479, -3396, 138.518, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 23, 'pull', 0, 3507.66, -3382.485, 134.497, 13.5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10381,10382,10390,10391,10405', 'pull group 3; stand pull'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 24, 'move', 0, 3479, -3396, 138.518, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 25, 'rest', 0, 3479, -3396, 138.518, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 26, 'move', 0, 3479, -3396, 138.518, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 27, 'pull', 0, 3493.73, -3381.42, 135.232, 8, 0, 12, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10411', 'patrol eye (20300836): stand pull, centre on its loop node 20.7 yd from the stand (path 803008360)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 28, 'wait_clear', 0, 3479, -3396, 138.518, 8, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 398, '', 'wait for the patroller 20300836 (path 803008360): its stand pull goes out within a loop; the wait holds up to 398 s'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 29, 'move', 0, 3512, -3405, 135.089, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 30, 'rest', 0, 3512, -3405, 135.089, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 31, 'move', 0, 3512, -3405, 135.089, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 32, 'pull', 0, 3542.304, -3421.087, 135.284, 9.1, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10381,10382,10390,10391', 'pull south pack; stand pull'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 33, 'rest', 0, 3516.8, -3372.762, 134.712, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 34, 'move', 0, 3516.8, -3372.762, 134.712, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 35, 'pull', 0, 3549.507, -3378.697, 132.762, 11, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10381,10382,10390,10391', 'pull group 4; stand pull'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 36, 'move', 0, 3512, -3401, 134.45, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 37, 'rest', 0, 3512, -3401, 134.45, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 38, 'move', 0, 3512, -3401, 134.45, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 39, 'pull', 0, 3535.26, -3386.41, 132.376, 8, 0, 12, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10414', 'patrol horror (20053943): stand pull first, before pull groups 4 and 5 whose fights its lap crosses (strat-fall-2209 step 36); centre on its loop node 22.3 yd from the stand (path 800539430)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 40, 'wait_clear', 0, 3512, -3401, 134.45, 8, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 205, '', 'wait for the patroller 20053943 (path 800539430): its stand pull goes out within a loop; the wait holds up to 205 s'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 41, 'move', 0, 3549.507, -3378.697, 132.762, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 42, 'rest', 0, 3549.507, -3378.697, 132.762, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 43, 'move', 0, 3549.507, -3378.697, 132.762, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 44, 'pull', 0, 3540.46, -3348.3, 130.39, 9.5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10381,10382,10390,10391', 'pull group 5; stand pull (after the patrol horror, strat-fall-2209)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 45, 'move', 0, 3549.507, -3378.697, 132.762, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'back on the group 5 stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 46, 'move', 0, 3539, -3361, 131.806, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 47, 'rest', 0, 3539, -3361, 131.806, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 48, 'move', 0, 3539, -3361, 131.806, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 49, 'pull', 0, 3573.844, -3345.83, 129.35, 12.2, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10382,10390,10391', 'pull group 6; stand pull'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 50, 'move', 0, 3561, -3351, 130.492, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 51, 'rest', 0, 3561, -3351, 130.492, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 52, 'move', 0, 3561, -3351, 130.492, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 53, 'pull', 0, 3561.08, -3317.721, 130.117, 11.5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10381,10382,10390,10391', 'pull group 7; stand pull'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 54, 'move', 0, 3563, -3351, 130.644, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 55, 'rest', 0, 3563, -3351, 130.644, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 56, 'move', 0, 3563, -3351, 130.644, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 57, 'pull', 0, 3550.54, -3329.76, 129.357, 8, 0, 12, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10405', 'patrol ghoul north (20053674): stand pull, centre on its loop node 24.6 yd from the stand (path 800536740)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 58, 'move', 0, 3537, -3337, 130.262, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'fix1: stand for the patroller 20053674 pull (the 3563 stand never saw it)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 59, 'pull', 0, 3534.63, -3325.34, 129.766, 8, 0, 12, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10405', 'fix1: patrol ghoul north (20053674): stand pull from 3537 -3337, centre on its loop node 5 (path 800536740)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 60, 'wait_clear', 0, 3537, -3337, 130.262, 8, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 120, '', 'wait for the patroller 20053674 (path 800536740): its stand pull goes out within a loop; the wait holds up to 120 s'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 61, 'move', 0, 3537, -3337, 130.262, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 62, 'rest', 0, 3537, -3337, 130.262, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 63, 'move', 0, 3537, -3337, 130.262, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 64, 'pull', 0, 3509.564, -3319.695, 131.143, 10.8, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10382,10390,10391,10393', 'pull group 9; stand pull'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 65, 'move', 0, 3505, -3321, 131.046, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 66, 'rest', 0, 3505, -3321, 131.046, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 67, 'move', 0, 3505, -3321, 131.046, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 68, 'pull', 0, 3481.094, -3299.092, 131.154, 10.5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '11082,10381,10390,10391', 'pull group 12; stand pull'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 69, 'rest', 0, 3629.958, -3330.831, 123.74, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'rest to the ordinary lines first, where the last fight ended; the full rest after it then has its own 60 s (strat-fall-2209 step 68: the cap ran out at 58 % mana)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 70, 'rest', 0, 3629.958, -3330.831, 123.74, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 71, 'move', 0, 3629.958, -3330.831, 123.74, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 72, 'pull', 0, 3662.987, -3324.819, 123.759, 7.9, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10382,10390,10391', 'pull group 34 (road); stand pull'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 73, 'move', 0, 3646.326, -3348.535, 125.817, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 74, 'rest', 0, 3646.326, -3348.535, 125.817, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 75, 'move', 0, 3646.326, -3348.535, 125.817, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 76, 'pull', 0, 3676.02, -3357.744, 126.564, 10.6, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10381,10382,10390,10391', 'pull group 35 (road); stand pull'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 77, 'move', 0, 3636, -3346, 126.09, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 78, 'rest', 0, 3636, -3346, 126.09, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 79, 'move', 0, 3636, -3346, 126.09, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 80, 'pull', 0, 3651.34, -3332.35, 123.537, 8, 0, 12, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10411', 'patrol eye east (20300837): stand pull, centre on its loop node 20.5 yd from the stand (path 803008370)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 81, 'wait_clear', 0, 3636, -3346, 126.09, 8, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 562, '', 'wait for the patroller 20300837 (path 803008370): its stand pull goes out within a loop; the wait holds up to 562 s'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 82, 'move', 0, 3636, -3346, 126.09, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 83, 'rest', 0, 3636, -3346, 126.09, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 84, 'move', 0, 3636, -3346, 126.09, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 85, 'pull', 0, 3659.59, -3336.16, 123.812, 8, 0, 12, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10414', 'patrol east horror (20053953): stand pull, centre on its loop node 25.6 yd from the stand (path 800539530)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 86, 'wait_clear', 0, 3636, -3346, 126.09, 8, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 213, '', 'wait for the patroller 20053953 (path 800539530): its stand pull goes out within a loop; the wait holds up to 213 s'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 87, 'move', 0, 3640, -3343, 125.418, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 88, 'rest', 0, 3640, -3343, 125.418, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 89, 'move', 0, 3640, -3343, 125.418, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 90, 'pull', 0, 3663.97, -3342.5, 124.366, 8, 0, 12, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10405', 'patrol east ghoul (20053299): stand pull, centre on its loop node 24.0 yd from the stand (path 800532990)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 91, 'wait_clear', 0, 3640, -3343, 125.418, 8, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 163, '', 'wait for the patroller 20053299 (path 800532990): its stand pull goes out within a loop; the wait holds up to 163 s'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 92, 'move', 0, 3670, -3327, 124.146, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 93, 'rest', 0, 3670, -3327, 124.146, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 94, 'move', 0, 3670, -3327, 124.146, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 95, 'pull', 0, 3682.09, -3293.915, 127.792, 11.8, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10381,10382,10390,10391,10405', 'pull group 33 (road); stand pull'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 96, 'move', 0, 3681, -3360, 127.982, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 97, 'rest', 0, 3681, -3360, 127.982, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 98, 'move', 0, 3681, -3360, 127.982, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 99, 'pull', 0, 3692.837, -3396.793, 132.168, 17.5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10381,10390,10391,10405', 'pull group 36 (road); stand pull'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 100, 'move', 0, 3680, -3363, 128.162, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 101, 'rest', 0, 3680, -3363, 128.162, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 102, 'move', 0, 3680, -3363, 128.162, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 103, 'pull', 0, 3690.87, -3384.11, 130.933, 8, 0, 12, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10405', 'patrol ghoul east south (20053290): stand pull, centre on its loop node 23.7 yd from the stand (path 800532900)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 104, 'wait_clear', 0, 3680, -3363, 128.162, 8, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 120, '', 'wait for the patroller 20053290 (path 800532900): its stand pull goes out within a loop; the wait holds up to 120 s'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 105, 'move', 0, 3676, -3292, 128.227, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 106, 'rest', 0, 3676, -3292, 128.227, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 107, 'move', 0, 3676, -3292, 128.227, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 108, 'pull', 0, 3672.06, -3264.63, 127.877, 5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10405', 'pull group 32 (road); stand pull'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 109, 'move', 0, 3676, -3292, 128.227, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'back on the group 32 stand: 57.6 yd from group 37 (at 3703 -3276, 26.4 yd from its wandering cadavers, the rest drew all seven, strat-r6a-2244)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 110, 'rest', 0, 3676, -3292, 128.227, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'rest to the full lines before pull group 37, 57.6 yd from it (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 111, 'move', 0, 3699.76, -3277.92, 129.317, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull group 37 stand: 30.1 yd from its nearest cadavers 20052210/20053164 (wanderers), every other living unit 71 yd or more; on the road from the group 32 stand (strat-r6a-2244)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 112, 'pull', 0, 3731.99, -3262.383, 128.617, 8, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10381,10382,10390,10391', 'pull group 37 (road); stand pull'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 113, 'move', 0, 3685, -3237, 127.467, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 114, 'rest', 0, 3685, -3237, 127.467, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 115, 'move', 0, 3685, -3237, 127.467, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 116, 'pull', 0, 3677.505, -3209.72, 127.216, 5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10419,10424', 'camp south pair (F82); stand pull'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 117, 'move', 0, 3688, -3221, 127.474, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 118, 'rest', 0, 3688, -3221, 127.474, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 119, 'move', 0, 3688, -3221, 127.474, 0, 0, 0, 0, 0, 0, 0, 0, '3701.2 -3182.2 3659 -3217.6', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 120, 'pull', 0, 3698.47, -3197.32, 127.892, 5, 0, 0, 0, 0, 0, 0, 0, '3701.2 -3182.2 3659 -3217.6', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '10391', 'camp east skeleton 3698 - plain pull, no stand sees it'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 121, 'move', 0, 3678, -3215, 127.474, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 122, 'rest', 0, 3678, -3215, 127.474, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 123, 'move', 0, 3678, -3215, 127.474, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 124, 'pull', 0, 3662.253, -3193.507, 126.655, 5.2, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10418,10420', 'camp south trio (F75); stand pull'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 125, 'move', 0, 3678, -3209, 127.474, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 126, 'rest', 0, 3678, -3209, 127.474, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 127, 'move', 0, 3678, -3209, 127.474, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 128, 'pull', 0, 3678.555, -3179.46, 126.457, 6.1, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10419,10424', 'camp east pair (F79); stand pull'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 129, 'move', 0, 3671, -3207, 127.379, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 130, 'rest', 0, 3671, -3207, 127.379, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 131, 'move', 0, 3671, -3207, 127.379, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 132, 'pull', 0, 3645.58, -3209.03, 129.123, 5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10391', 'pull group 31; stand pull'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 133, 'move', 0, 3666, -3203, 126.971, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 134, 'rest', 0, 3666, -3203, 126.971, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 135, 'move', 0, 3666, -3203, 126.971, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 136, 'pull', 0, 3662.297, -3175.7, 126.602, 5.1, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10418,10419', 'camp middle trio (F73); stand pull'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 137, 'move', 0, 3656, -3198, 127.48, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 138, 'rest', 0, 3656, -3198, 127.48, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 139, 'move', 0, 3656, -3198, 127.48, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 140, 'pull', 0, 3636.653, -3174.123, 128.621, 5.7, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10390,10391,10418', 'camp west trio (F97); stand pull'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 141, 'move', 0, 3656, -3188, 127.061, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 142, 'rest', 0, 3656, -3188, 127.061, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 143, 'move', 0, 3656, -3188, 127.061, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 144, 'pull', 0, 3660.923, -3158.933, 128.554, 5.6, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10418,10420', 'camp north trio (F69); stand pull'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 145, 'move', 0, 3637, -3186, 128.849, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 146, 'rest', 0, 3637, -3186, 128.849, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 147, 'move', 0, 3637, -3186, 128.849, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 148, 'pull', 0, 3613.03, -3176.76, 132.106, 5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10391', 'camp west skeleton 3613; stand pull'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 149, 'move', 0, 3660, -3164, 128.051, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 150, 'rest', 0, 3660, -3164, 128.051, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 151, 'move', 0, 3660, -3164, 128.051, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 152, 'pull', 0, 3684.843, -3152.167, 127.321, 6.1, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10390,10391,10418', 'camp north-east trio (F98); stand pull'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 153, 'move', 0, 3679, -3168, 126.873, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 154, 'rest', 0, 3679, -3168, 126.873, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 155, 'move', 0, 3679, -3168, 126.873, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 156, 'pull', 0, 3705.17, -3168.02, 127.73, 5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10391', 'camp east skeleton 3705; stand pull'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 157, 'boss', 10808, 3614.7, -3187.64, 131.406, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 30, '', 'Timmy the Cruel: summoned by the death of Crimson Guardsman 20054070 (row 142) and gone without a corpse when he dies; waived when absent after 30 s, pulled when alive at his spot (strat-r7b-0717)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 158, 'move', 0, 3641, -3144, 136.211, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 159, 'rest', 0, 3641, -3144, 136.211, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 160, 'move', 0, 3641, -3144, 136.211, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 162, 'move', 0, 3651.671, -3116.822, 134.94, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 163, 'rest', 0, 3651.671, -3116.822, 134.94, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 164, 'move', 0, 3650.745, -3108.514, 134.94, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand: the probed point in sight of the east mouth pack (strat-los-probe3-1504 map read los 1/1/1/1)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 165, 'pull', 0, 3660.93, -3093.673, 134.2, 5, 0, 25, 0, 0, 0, 0, 0, '3670.3 -3081.3 3621.2 -3115.8', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 83894272, 0, '10418,10420', 'post-boss hall east mouth (20054055); no-walk stand pull from 3650.7 -3108.5 (in sight, 15.2-20.4 yd), patrol clearance 25 yd; never a plain pull (strat-full2-0805: the plain pull walked into the north trio)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 166, 'rest', 0, 3651.671, -3116.822, 134.94, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'full rest and fight point for the north trio, out of sight of the hall'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 167, 'move', 0, 3652, -3101.5, 134.3, 0, 0, 0, 0, 0, 0, 0, 0, '3670.3 -3081.3 3621.2 -3115.8', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'stand: sees 20054088 and both patrol turns, 22 yd from the nearer turn'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 168, 'pull', 0, 3646.46, -3076.75, 134.205, 2.5, 0, 35, 0, 0, 0, 0, 0, '3670.3 -3081.3 3621.2 -3115.8', NULL, 3, NULL, NULL, NULL, NULL, NULL, NULL, 83894272, 0, '10419', 'north trio by its Conjuror 20054088 - shot only while the hall pair walks away - fought at seq 166'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 169, 'rest', 0, 3651.671, -3116.822, 134.94, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'full rest and fight point for the hall pair'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 170, 'move', 0, 3658, -3100, 134.333, 0, 0, 0, 0, 0, 0, 0, 0, '3637 -3070 3637 -3110', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 64, 0, '', 'stand for the hall pair: sees the last 8 yd of its lap, never the middle four'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 171, 'pull', 0, 3645.3, -3080.5, 134.1, 7, 0, 1, 0, 0, 0, 0, 0, '3637 -3070 3637 -3110', NULL, 3, 240, NULL, NULL, NULL, NULL, NULL, 83894400, 0, '10418,10419', 'hall pair 20054053 and 20054081: shot at its north-east turn, fought at seq 169, ends when both are dead'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 172, 'rest', 0, 3652, -3101.5, 134.3, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'full rest, and the fight point of the middle four, out of their sight'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 173, 'move', 0, 3642, -3083.5, 134.2, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 64, 0, '', 'stand for the middle four: sees all four, 22 to 28 yd off'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 174, 'pull', 0, 3620.465, -3094.97, 134.165, 6.5, 0, 15, 0, 0, 0, 0, 0, '3637 -3070 3637 -3110', NULL, 3, NULL, NULL, NULL, NULL, 90, NULL, 83894400, 0, '10418,10419', 'middle four (20054068/071/084/085), shot from seq 173 - fought at seq 172, nobody goes west of x 3637'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 175, 'rest', 0, 3652, -3101.5, 134.3, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'rest before the second formation'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 176, 'move', 0, 3642, -3083.5, 134.2, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 64, 0, '', 'stand for the second formation'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 177, 'pull', 0, 3620.465, -3094.97, 134.165, 6.5, 0, 15, 0, 0, 0, 0, 0, '3637 -3070 3637 -3110', NULL, 3, NULL, NULL, NULL, NULL, 90, NULL, 83894400, 0, '10418,10419', 'second formation (20054071/085) of the middle four'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 178, 'move', 0, 3646, -3114, 134.94, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 179, 'rest', 0, 3646, -3114, 134.94, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 180, 'move', 0, 3646, -3114, 134.94, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 181, 'pull', 0, 3600.59, -3109.125, 134.163, 6, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '10420', 'pull group 24: the static 10420 pair (formation 20054089) at its spawn, stand pull from 3646 -3114; the two patrollers ride along as patrol rows (strat-full2-0941 steps 174-175)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 182, 'wait_clear', 0, 3659, -3096, 134.407, 8, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 120, '', 'wait for the patroller 20054053 (path 800540530): its stand pull goes out within a loop; the wait holds up to 120 s'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 183, 'rest', 0, 3620.174, -3079.261, 135.74, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'r13: full rest at the 178 fight-back point before the wait_clear (r11b/r12b: the 178 rest cap ended short)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 184, 'wait_clear', 0, 3592.455, -3086.985, 135.748, 5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 120, '', 'wait from the 3620.2 -3079.3 stand until the Crimson Gallants group 24''s 10420s summoned here (60 s idle) are gone (strat-r22b: 51 s)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 185, 'move', 0, 3621, -3101, 134.62, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', '176 test: east bend and fight point before S4'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 186, 'move', 0, 3620.17, -3079.26, 135.74, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'to the start of the hall sneak, no sight of the hall packs or their laps'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 187, 'rest', 0, 3620.17, -3079.26, 135.74, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'full rest before the hall sneak'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 188, 'move', 0, 3620.17, -3079.26, 135.74, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 64, 0, '', 'hall sneak: start point (exact)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 189, 'sneak', 0, 3561, -3061, 135.465, 0, 9172, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '10418,10419,10420', 'hall sneak: Invisibility Potion 9172 past both hall patrollers, the west pair and group 26 - none of them is fought'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 190, 'move', 0, 3561, -3061, 135.465, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 191, 'rest', 0, 3561, -3061, 135.465, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 192, 'move', 0, 3561, -3061, 135.465, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 193, 'pull', 0, 3543, -3070, 135.495, 7, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, 240, NULL, NULL, NULL, NULL, NULL, 0, 0, '10424,10426', 'pull group 27: a plain pull (the 3561 -3061 stand has no sight of the 20054227 lap end, strat-fall-2209 step 198; the plain pull after resume cleared with 0 deaths)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 194, 'wait_clear', 0, 3561, -3061, 135.465, 8, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 120, '', 'wait for the patroller 20054208 (path 800542270): its stand pull goes out within a loop; the wait holds up to 120 s'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 195, 'open', 176194, 3541.94, -3068.55, 135.66, 0, 7146, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'walk-up open of 176194 (leg 0 has no Door need for it) before the two mobs behind it are pulled'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 196, 'pull', 0, 3540, -3064, 135.67, 7, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, 240, NULL, NULL, NULL, NULL, NULL, 0, 0, '10424,10425', 'the two behind 176194 (patroller 20054227 and battle mage 20300967), after the door is open'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 197, 'move', 0, 3543, -3070, 135.495, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the pull stand'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 198, 'rest', 0, 3543, -3070, 135.495, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 199, 'move', 0, 3534, -3055.5, 135.33, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'pull stand for group 29: east of the corridor bend, out of the pack''s sight, 21-27 yd from it; first sight within the 8 yd step-off (strat-r14a: 24 yd off 3543 -3070)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 200, 'pull', 0, 3513.09, -3066.707, 135.059, 5.2, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 8192, 0, '11043,10422,10424,10425', 'pull group 29 (20052141): stand pull from 3534.0 -3055.5 behind the bend, the casters come round the corner (strat-r20a step 203: the plain pull killed the tank and the mage)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 201, 'move', 0, 3543, -3070, 135.495, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path to the fight point of group 30 (fight-back target, the group 27 rest point)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 202, 'rest', 0, 3543, -3070, 135.495, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'rest to the full lines on the fight point: group 30 is fought here, 40 yd from the groups 39/40 and off the lap lane of 20054227 (full run 1, step 207: the stand fight wiped all five)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 203, 'move', 0, 3513.5, -3069, 135.08, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'stand for the east trio of group 39, out of sight of group 30'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 204, 'pull', 0, 3488.157, -3082.9, 135.052, 4, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 83894272, 0, '10424,10425', 'east trio of group 39 (20054223/224/231) before group 30 - fought at seq 217'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 205, 'rest', 0, 3543, -3070, 135.495, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'full rest before group 30'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 206, 'move', 0, 3518.574, -3069.514, 135.74, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'way to group 30, no stand sees it'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 207, 'pull', 0, 3503.82, -3094.523, 135.751, 5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '10424,10426', 'pull group 30 - plain pull, its only opener is 8 yd from it and 11 yd from the trio killed at seq 219'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 208, 'move', 0, 3518.574, -3069.514, 135.74, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'back out of the alcove'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 209, 'rest', 0, 3518.574, -3069.514, 135.74, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'full rest before the rest of group 39'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 210, 'pull', 0, 3482.7, -3080.55, 135.44, 16.9, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '10424,10425,11043', 'rest of group 39: lap pair, two Monks, one Gallant'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 211, 'pull', 0, 3467.43, -3070.42, 135.06, 5.5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '10424,10425', 'pull group 40'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 212, 'rest', 0, 3467.43, -3070.42, 135.06, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'r13: full rest on the group 40 point before group 41 and Galford (34.9 yd); r12b: 43-46 % at 210, wipe'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 213, 'pull', 0, 3439, -3089.58, 135.09, 5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '10424,10425', 'pull group 41'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 214, 'boss', 10811, 3455.96, -3103.41, 136.545, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'boss'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 0, 215, 'rest', 0, 3455.96, -3103.41, 136.545, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1048576, 0, '', 'rest to the full lines at the 212 boss fight point before leg 1 (Crimson Monks 11043 engage at step 213 at 29-77% health)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 1, 0, 10391, 3426.92, -3382.65, 141.453, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 1, 1, 10390, 3425.2, -3375.6, 141.644, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 1, 2, 10390, 3430.46, -3379.73, 141.272, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 1, 3, 10391, 3436.71, -3376.48, 141.127, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 1, 4, 10390, 3434.84, -3382.84, 141.186, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 5, 0, 10381, 3456.69, -3380.28, 139.491, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 5, 1, 10382, 3451.12, -3389.37, 141.026, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 5, 2, 10390, 3455.04, -3386.3, 140.066, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 5, 3, 10390, 3452.27, -3393.72, 141.604, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 5, 4, 10382, 3460.12, -3391.96, 140.238, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 5, 5, 10382, 3455.18, -3391.59, 140.725, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 5, 6, 10391, 3452.45, -3394.74, 141.756, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 9, 0, 10405, 3544.56, -3418.9, 135.078, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 15, 0, 10405, 3543.17, -3421.47, 135.277, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 19, 0, 10382, 3485.15, -3381.47, 135.3, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 19, 1, 10382, 3486.32, -3371.74, 135.1, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 19, 2, 10382, 3485.49, -3376.24, 135.066, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 19, 3, 10390, 3470.55, -3371.27, 136.552, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 19, 4, 10390, 3485.49, -3376.24, 135.066, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 19, 5, 10391, 3475.46, -3370.81, 135.877, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 19, 6, 10391, 3480.35, -3372.45, 135.065, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 23, 0, 10381, 3505.27, -3378.88, 134.582, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 23, 1, 10382, 3514.27, -3388.08, 133.222, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 23, 2, 10382, 3503.38, -3388.27, 134.836, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 23, 3, 10390, 3512.31, -3376.45, 134.587, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 23, 4, 10390, 3513.24, -3375.34, 134.883, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 23, 5, 10391, 3514.27, -3393.63, 133.714, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 23, 6, 10391, 3497.48, -3379.11, 135.253, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 23, 7, 10405, 3501.06, -3380.12, 134.9, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 27, 0, 10411, 3479.97, -3306.24, 130.478, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 32, 0, 10381, 3541.29, -3425.16, 135.546, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 32, 1, 10382, 3550.21, -3421.96, 135.874, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 32, 2, 10382, 3542.26, -3419.04, 135.031, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 32, 3, 10390, 3535.83, -3416.23, 134.661, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 32, 4, 10390, 3547.97, -3427.44, 135.729, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 32, 5, 10391, 3541.83, -3413.87, 134.467, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 32, 6, 10391, 3536.74, -3423.91, 135.678, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 35, 0, 10381, 3546.78, -3386.96, 133.048, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 35, 1, 10382, 3545.27, -3381.85, 132.547, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 35, 2, 10382, 3554.79, -3369.68, 132.578, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 35, 3, 10390, 3550.8, -3386.03, 133.597, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 35, 4, 10390, 3551.97, -3371.45, 132.314, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 35, 5, 10391, 3550.92, -3378.58, 132.764, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 35, 6, 10391, 3546.02, -3376.33, 132.486, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 39, 0, 10414, 3504.97, -3312.3, 130.53, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 44, 0, 10381, 3539.78, -3343.31, 129.697, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 44, 1, 10382, 3534.21, -3345.59, 130.653, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 44, 2, 10390, 3544.59, -3340.91, 129.432, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 44, 3, 10390, 3535.89, -3351.38, 131.246, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 44, 4, 10390, 3540.67, -3351.09, 130.451, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 44, 5, 10391, 3537.68, -3355.87, 131.341, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 44, 6, 10391, 3543.4, -3349.95, 129.913, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 49, 0, 10382, 3578.67, -3347.97, 129.653, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 49, 1, 10382, 3574.97, -3343.18, 128.983, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 49, 2, 10382, 3569.41, -3346.16, 129.924, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 49, 3, 10390, 3563.91, -3351.76, 130.562, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 49, 4, 10390, 3564.66, -3347.12, 129.834, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 49, 5, 10391, 3580, -3340.8, 128.446, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 49, 6, 10391, 3585.29, -3343.82, 128.051, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 53, 0, 10381, 3560.17, -3312.98, 130.42, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 53, 1, 10381, 3571.87, -3319.62, 130.192, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 53, 2, 10382, 3562.86, -3324.1, 129.675, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 53, 3, 10390, 3554.91, -3311.05, 130.428, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 53, 4, 10390, 3551.75, -3318.7, 129.777, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 53, 5, 10391, 3560.96, -3317.32, 130.233, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 53, 6, 10391, 3565.04, -3320.28, 130.093, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 57, 0, 10405, 3503.71, -3314.55, 130.348, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 59, 0, 10405, 3503.71, -3314.55, 130.348, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 64, 0, 10382, 3515.04, -3316.57, 131.35, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 64, 1, 10382, 3506.87, -3323.48, 130.974, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 64, 2, 10382, 3509.24, -3313.61, 130.941, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 64, 3, 10390, 3506.53, -3315.25, 130.68, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 64, 4, 10390, 3511.27, -3318.14, 131.258, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 64, 5, 10391, 3504.22, -3328.45, 131.161, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 64, 6, 10391, 3513.75, -3325.92, 131.746, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 64, 7, 10393, 3509.59, -3316.14, 131.031, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 68, 0, 11082, 3475.54, -3293.27, 132.054, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 68, 1, 10381, 3474.74, -3300.15, 132.174, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 68, 2, 10381, 3477.86, -3305.73, 130.871, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 68, 3, 10381, 3481.05, -3308.16, 130.399, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 68, 4, 10390, 3490.28, -3295.28, 130.498, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 68, 5, 10390, 3483.86, -3299.56, 130.856, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 68, 6, 10391, 3477.98, -3297.18, 131.499, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 68, 7, 10391, 3487.44, -3293.41, 130.884, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 72, 0, 10382, 3667.63, -3328.37, 123.758, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 72, 1, 10382, 3658.89, -3320.39, 123.878, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 72, 2, 10382, 3664.81, -3319.01, 124.366, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 72, 3, 10390, 3666.9, -3322.76, 123.613, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 72, 4, 10390, 3661.63, -3329.61, 123.558, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 72, 5, 10391, 3664.58, -3325.37, 123.532, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 72, 6, 10391, 3656.47, -3328.22, 123.607, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 76, 0, 10381, 3682.73, -3357.95, 127.543, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 76, 1, 10382, 3674.54, -3366.41, 127.147, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 76, 2, 10382, 3667.95, -3359.68, 125.976, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 76, 3, 10390, 3680.7, -3363.56, 128.021, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 76, 4, 10390, 3670.59, -3352.4, 125.407, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 76, 5, 10391, 3675.72, -3355.71, 126.064, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 76, 6, 10391, 3679.91, -3348.5, 125.79, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 80, 0, 10411, 3602.92, -3488.06, 135.879, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 85, 0, 10414, 3715.01, -3257.74, 127.507, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 90, 0, 10405, 3698.03, -3400.21, 132.125, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 95, 0, 10381, 3682.91, -3292.13, 127.906, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 95, 1, 10381, 3686.92, -3295.15, 128.064, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 95, 2, 10382, 3678.92, -3283.11, 127.833, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 95, 3, 10390, 3687.3, -3303.76, 127.508, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 95, 4, 10390, 3681.62, -3298.35, 127.457, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 95, 5, 10391, 3679.71, -3291.16, 127.943, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 95, 6, 10391, 3676.31, -3295.03, 127.757, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 95, 7, 10405, 3683.03, -3292.63, 127.867, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 99, 0, 10381, 3689.05, -3388.88, 131.576, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 99, 1, 10381, 3688.14, -3393.81, 132.071, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 99, 2, 10381, 3701.04, -3390.68, 132.005, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 99, 3, 10390, 3698.26, -3396.78, 132.03, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 99, 4, 10390, 3692.79, -3387.9, 131.515, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 99, 5, 10391, 3693.51, -3391.12, 131.853, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 99, 6, 10391, 3692.67, -3397.77, 132.193, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 99, 7, 10405, 3688.22, -3413.07, 133.199, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 99, 8, 10405, 3691.85, -3411.13, 133.07, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 103, 0, 10405, 3720.41, -3467.63, 129.765, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 108, 0, 10405, 3671.39, -3266.41, 127.872, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 108, 1, 10405, 3672.73, -3262.85, 127.883, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 112, 0, 10381, 3736.66, -3256.57, 129.281, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 112, 1, 10382, 3734.98, -3267.27, 129.133, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 112, 2, 10382, 3725.71, -3262.73, 127.86, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 112, 3, 10390, 3736.98, -3263.34, 129.114, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 112, 4, 10390, 3730.61, -3256.88, 128.189, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 112, 5, 10391, 3731.19, -3263.01, 128.295, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 112, 6, 10391, 3727.8, -3266.88, 128.444, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 116, 0, 10419, 3680.66, -3207.96, 127.269, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 116, 1, 10424, 3674.35, -3211.48, 127.163, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 120, 0, 10391, 3698.47, -3197.32, 127.892, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 124, 0, 10418, 3665.86, -3190.78, 126.324, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 124, 1, 10418, 3659.01, -3196.85, 126.949, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 124, 2, 10420, 3661.89, -3192.89, 126.691, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 128, 0, 10419, 3683.18, -3176.32, 126.596, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 128, 1, 10424, 3673.93, -3182.6, 126.318, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 132, 0, 10391, 3645.58, -3209.03, 129.123, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 136, 0, 10418, 3658.43, -3178.07, 126.696, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 136, 1, 10418, 3665.62, -3173.88, 126.551, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 136, 2, 10419, 3662.84, -3175.15, 126.559, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 140, 0, 10390, 3635.44, -3174.83, 128.762, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 140, 1, 10391, 3640.94, -3177.05, 128.045, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 140, 2, 10418, 3633.58, -3170.49, 129.056, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 144, 0, 10418, 3656.91, -3161.94, 128.359, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 144, 1, 10418, 3664.29, -3157.06, 128.357, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 144, 2, 10420, 3661.57, -3157.8, 128.945, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 148, 0, 10391, 3613.03, -3176.76, 132.106, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 152, 0, 10390, 3687.01, -3155.88, 127.187, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 152, 1, 10391, 3686.8, -3152.24, 127.372, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 152, 2, 10418, 3680.72, -3148.38, 127.405, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 156, 0, 10391, 3705.17, -3168.02, 127.73, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 165, 0, 10418, 3660.57, -3096.98, 134.2, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 165, 1, 10418, 3658.14, -3092.85, 134.2, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 165, 2, 10420, 3663.41, -3093.63, 134.2, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 165, 3, 10420, 3661.6, -3091.23, 134.2, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 168, 0, 10419, 3646.46, -3076.75, 134.205, 'pack', 'north trio Conjuror'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 171, 0, 10419, 3604.93, -3108.86, 134.121, 'pack', 'hall pair Conjuror'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 171, 1, 10418, 3602.04, -3104.57, 134.121, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 174, 0, 10418, 3623.2, -3100.3, 134.207, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 174, 1, 10419, 3616.1, -3091.5, 134.205, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 177, 0, 10418, 3622.81, -3092.95, 134.124, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 177, 1, 10419, 3619.75, -3095.13, 134.124, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 181, 0, 10420, 3601.9, -3110.34, 134.122, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 181, 1, 10420, 3599.28, -3107.91, 134.204, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 193, 0, 10424, 3545.55, -3079.63, 135.08, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 193, 1, 10424, 3542.75, -3075.05, 135.08, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 193, 2, 10426, 3541.75, -3080.57, 135.08, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 193, 3, 10426, 3539.68, -3078.36, 135.08, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 196, 0, 10424, 3539.37, -3064.11, 135.668, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 196, 1, 10425, 3540.86, -3063.58, 135.668, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 200, 0, 11043, 3512.14, -3071.1, 135.08, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 200, 1, 10422, 3513.84, -3062.16, 134.997, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 200, 2, 10424, 3516.3, -3067.8, 135.08, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 200, 3, 10425, 3510.08, -3065.77, 135.08, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 204, 0, 10424, 3490.27, -3084.98, 135.08, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 204, 1, 10425, 3487.07, -3083.6, 134.997, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 204, 2, 10424, 3487.13, -3080.12, 135.08, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 207, 0, 10424, 3500.78, -3094.38, 135.751, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 207, 1, 10424, 3506.84, -3093.61, 135.751, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 207, 2, 10426, 3503.84, -3095.58, 135.751, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 210, 0, 11043, 3478.51, -3089.73, 136.629, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 210, 1, 11043, 3473.06, -3093.76, 136.629, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 210, 2, 10425, 3487.97, -3068.89, 135.002, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 210, 3, 10424, 3486.69, -3069.45, 135.003, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 210, 4, 10424, 3470.86, -3073.86, 135.088, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 211, 0, 10425, 3465.81, -3071.69, 135.002, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 211, 1, 10424, 3465.61, -3065.72, 135.084, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 213, 0, 10424, 3438.29, -3086.37, 135.085, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 213, 1, 10424, 3441.98, -3092.17, 135.086, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 213, 2, 10425, 3436.74, -3090.19, 135.085, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 0, 214, 0, 10811, 3455.96, -3103.41, 136.545, 'boss', ''
FROM DUAL WHERE @g_stratholme_live = 1;

DELETE FROM `ai_dungeon_step_unit` WHERE @g_stratholme_live = 1 AND `plan` = 'stratholme_live' AND `leg` = 2;
DELETE FROM `ai_dungeon_step` WHERE @g_stratholme_live = 1 AND `plan` = 'stratholme_live' AND `leg` = 2;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 2, 0, 'move', 0, 3434.667, -3050.667, 136.54, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 2, 1, 'move', 0, 3436, -3070.933, 136.807, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 2, 2, 'move', 0, 3436.267, -3073.066, 136.807, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 2, 3, 'move', 0, 3438.933, -3076.533, 136.54, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 2, 4, 'move', 0, 3440.8, -3077.066, 135.207, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 2, 5, 'move', 0, 3445.6, -3077.333, 135.207, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 2, 6, 'move', 0, 3447.467, -3077.066, 135.474, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 2, 7, 'move', 0, 3477.333, -3069.333, 135.207, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 2, 8, 'move', 0, 3478.667, -3069.066, 135.207, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 2, 9, 'move', 0, 3485.067, -3070.933, 135.207, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 2, 10, 'move', 0, 3492.8, -3074.4, 135.207, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 2, 11, 'move', 0, 3498.667, -3072, 135.207, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 2, 12, 'move', 0, 3528.267, -3061.066, 135.474, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 2, 13, 'move', 0, 3533.333, -3059.467, 135.474, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 2, 14, 'move', 0, 3544.267, -3068.266, 135.74, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 2, 15, 'move', 0, 3545.867, -3068.533, 135.74, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 2, 16, 'move', 0, 3550.667, -3066.667, 135.207, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 2, 17, 'move', 0, 3562.667, -3057.6, 135.207, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 2, 18, 'move', 0, 3566.133, -3054.133, 135.474, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 2, 19, 'move', 0, 3564.533, -3050.667, 135.74, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 2, 20, 'move', 0, 3562.667, -3047.733, 135.207, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 2, 21, 'pull', 0, 3551.15, -3022.98, 125, 6.5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '10425,10424', 'pull the pair 10425 + 10424 (Gallant 20054205 and its mate) as a plain pull on the Gallant lane''s south end (node 15), before the descent: its lap never returns within 3 yd of home, the stand cannot shoot the lane (strat full1-1221 step 236)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 2, 22, 'move', 0, 3555.2, -3037.066, 128.54, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 2, 23, 'move', 0, 3551.467, -3031.733, 125.607, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'path'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 2, 24, 'move', 0, 3542.63, -3020.91, 125.084, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'to'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 2, 25, 'pull', 0, 3550.78, -3017.71, 125.07, 12.1, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '10421,10423,10390,10391', 'pull group 0 (the pair 10425 + 10424 is the stand pull of seq 21)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 2, 26, 'pull', 0, 3578.34, -2997.96, 125.08, 5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '10422,10423,10421', 'pull group 4 (20054146) right after group 0: its sorcerer joined the group 1 fight in strat-full2-0805 and strat-r20a (step 239, tank dead both times)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 2, 27, 'pull', 0, 3569.18, -2967.86, 125.08, 5.1, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '10421,10423', 'pull group 3 (20054142), north of group 4, before group 1'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 2, 28, 'pull', 0, 3544.78, -2988.55, 125.06, 5.8, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '10423,10421,10424', 'pull group 1 (20054147) once groups 4 and 3 are dead: the nearest live pack is group 2, 23.6 yd off'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 2, 29, 'pull', 0, 3530.35, -2963.97, 125.08, 6.4, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '10421,10423', 'pull group 2 (20054140), the courtyard''s last'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 2, 30, 'move', 0, 3556, -3017.866, 125.074, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 2, 31, 'move', 0, 3562.667, -3008, 125.074, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 2, 32, 'move', 0, 3572.533, -2994.4, 128.807, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 2, 33, 'move', 0, 3573.6, -2992.267, 126.94, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 2, 34, 'move', 0, 3572.267, -2988.533, 125.074, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 2, 35, 'move', 0, 3570.933, -2986.667, 125.074, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 2, 36, 'move', 0, 3569.333, -2984.533, 125.074, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 2, 37, 'move', 0, 3546.933, -2975.467, 126.94, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 2, 38, 'move', 0, 3545.333, -2974.4, 125.074, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 2, 39, 'move', 0, 3544, -2971.2, 125.074, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 2, 40, 'move', 0, 3545.067, -2965.333, 125.074, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'approach path'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 2, 41, 'boss', 10997, 3573.57, -2937.31, 125.085, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 32768, 0, '', 'boss'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`, `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`, `entries`, `comment`) SELECT
  'stratholme_live', 2, 42, 'pull', 0, 3545.067, -2965.333, 125.074, 30, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '11054', 'after Cannon Master Willey: pull the Crimson Riflemen 11054 he left from the stand (no respawn; his waves stop)'
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 2, 21, 0, 10425, 3551.27, -3029.28, 125.001, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 2, 21, 1, 10424, 3552.18, -3028.45, 125.001, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 2, 25, 0, 10421, 3542.63, -3020.91, 125.084, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 2, 25, 1, 10423, 3543.48, -3012.08, 125.083, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 2, 25, 2, 10421, 3545.78, -3017.46, 125.083, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 2, 26, 0, 10422, 3575.44, -2997.55, 125.085, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 2, 26, 1, 10423, 3581.63, -2996.54, 125.083, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 2, 26, 2, 10421, 3577.94, -2999.8, 125.085, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 2, 27, 0, 10421, 3565.13, -2968.24, 125.085, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 2, 27, 1, 10423, 3568.78, -2966.41, 125.084, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 2, 27, 2, 10421, 3573.64, -2968.94, 125.085, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 2, 28, 0, 10423, 3547.5, -2993.13, 125.084, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 2, 28, 1, 10421, 3543.1, -2989.67, 125.085, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 2, 28, 2, 10424, 3547.11, -2985.55, 124.999, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 2, 28, 3, 10421, 3541.42, -2985.85, 125.084, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 2, 29, 0, 10421, 3530.25, -2969.89, 125.085, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 2, 29, 1, 10421, 3527.38, -2966.05, 125.084, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 2, 29, 2, 10423, 3534.15, -2959.55, 125.083, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 2, 29, 3, 10423, 3529.63, -2960.39, 125.083, 'pack', ''
FROM DUAL WHERE @g_stratholme_live = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) SELECT
  'stratholme_live', 2, 41, 0, 10997, 3573.57, -2937.31, 125.085, 'boss', ''
FROM DUAL WHERE @g_stratholme_live = 1;

COMMIT;
