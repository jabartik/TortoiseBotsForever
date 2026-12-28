-- sunken_temple: map 109, 8 legs, 4446 steps, 102 pull groups, 343 unit rows
--
-- The live run of 2026-12-28 (level 54) found three places and the long floor moves:
--   leg 2 seq 97 (live step 1389): group 7 (5259,8318,5267 at -575.59 187.54 -69.4, middle floor z -69.4)
--     is pulled from the route point at -561.87 182.4 -68.83 on the same floor (z -69.33), where the live
--     run fought the pack. The pull row and its seven unit rows move from old seq 237 to seq 97; old seq 237
--     becomes the move to the first upper-floor point -529.33 178.67 -54.03.
--   leg 2 seq 322-326 (old step 1614): the walk to the west stairs point -589.1 57.9 -67.3 is walked on foot
--     from four upper-floor and west-stairs route points; a pull at the stair point fights the 8318 wanderer
--     (spawn 20038085) with radius 15, which reaches no spawn of another pack.
--   leg 3 seq 184-199 (old step 1989): the 119.7 yd hop from the west stairs point to -515.5 149.3 -90.8 is
--     walked down the west stairs and round the lower ring on existing route points, every hop under 62 yd.
--   legs 3 to 5: the other floor-crossing hops over 100 yd get the same route points (upper ring, west stairs).
--
-- One content guard over the original rows of legs 2 to 5 (forever/tools/route_guard.py exact stored FLOAT
-- checksum); one transaction. The old rows move only behind the new points; no other leg changes.
-- Idempotent: a second run finds the guarded rows changed and writes nothing. Never edit this file once
-- applied; add a newer migration.
START TRANSACTION;
SET @g_st_route := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`,
  QUOTE(`kind`), `entry`, HEX(ST_AsWKB(POINT(`x`, 0))), HEX(ST_AsWKB(POINT(`y`, 0))), HEX(ST_AsWKB(POINT(`z`, 0))),
  HEX(ST_AsWKB(POINT(`radius`, 0))), `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`,
  QUOTE(`ledge`), IFNULL(HEX(ST_AsWKB(POINT(`stand_leash_yd`, 0))), 'N'), IFNULL(HEX(ST_AsWKB(POINT(`step_off_yd`, 0))),
  'N'), IFNULL(`patrol_wait_s`, 'N'), IFNULL(HEX(ST_AsWKB(POINT(`patrol_clear_yd`, 0))), 'N'), IFNULL(`pull_no_healer`,
  'N'), IFNULL(`rest_hp_pct`, 'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`),
  QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step`
  WHERE `plan` = 'sunken_temple' AND `leg` IN (2,3,4,5)) IN ('2854:6173555331797');
SET @g_st_route := @g_st_route = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, `seq`, `idx`, `entry`, HEX(ST_AsWKB(POINT(`x`, 0))), HEX(ST_AsWKB(POINT(`y`, 0))),
  HEX(ST_AsWKB(POINT(`z`, 0))), QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'sunken_temple' AND `leg` IN (2,3,4,5)) IN ('127:277302247047');
INSERT INTO `ai_route_skip` (`file`, `map`, `skipped`) SELECT
  '2026_12_28_13_tortoisebots_plan_sunken_temple_route_1228.sql', 109, @g_st_route = 0 FROM DUAL ON DUPLICATE
  KEY UPDATE `skipped` = LEAST(`skipped`, @g_st_route = 0);
SELECT @g_st_route AS guard_expect_1;

-- leg 2 seq 97: the group 7 pull stands on the pack's own middle floor (the live run fought it at step 1389)
UPDATE `ai_dungeon_step`
  SET `kind` = 'pull', `entry` = 0, `x` = -575.590, `y` = 187.540, `z` = -69.400, `radius` = 18.200,
      `entries` = '5259,8318,5267', `comment` = 'pull group 7'
  WHERE @g_st_route = 1 AND `plan` = 'sunken_temple' AND `leg` = 2 AND `seq` = 97;
-- the seven group 7 unit rows move from old seq 237 to the pull at seq 97
UPDATE `ai_dungeon_step_unit` SET `seq` = 97
  WHERE @g_st_route = 1 AND `plan` = 'sunken_temple' AND `leg` = 2 AND `seq` = 237;
-- old leg 2 seq 237 becomes the move to the first upper-floor point
UPDATE `ai_dungeon_step`
  SET `kind` = 'move', `entry` = 0, `x` = -529.333, `y` = 178.667, `z` = -54.030, `radius` = 0.000,
      `entries` = '', `comment` = 'upper-floor path'
  WHERE @g_st_route = 1 AND `plan` = 'sunken_temple' AND `leg` = 2 AND `seq` = 237;
-- leg 2 seq: old 323 and on move 5 seq down; old 322 moves 4; the four walk points go at 322-325
UPDATE `ai_dungeon_step` SET `seq` = `seq` + 30000
  WHERE @g_st_route = 1 AND `plan` = 'sunken_temple' AND `leg` = 2 AND `seq` BETWEEN 323 AND 512;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 29995
  WHERE @g_st_route = 1 AND `plan` = 'sunken_temple' AND `leg` = 2 AND `seq` BETWEEN 30323 AND 30512;
UPDATE `ai_dungeon_step` SET `seq` = `seq` + 4
  WHERE @g_st_route = 1 AND `plan` = 'sunken_temple' AND `leg` = 2 AND `seq` = 322;
-- leg 2 unit rows from old seq 324 on move 5 seq down (their targets are unused seqs)
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 5
  WHERE @g_st_route = 1 AND `plan` = 'sunken_temple' AND `leg` = 2 AND `seq` BETWEEN 324 AND 459;
-- leg 3 seq: old 744 and on move 26 seq down, then old 184 and on move 16 more; the ring block goes at 760
UPDATE `ai_dungeon_step` SET `seq` = `seq` + 30000
  WHERE @g_st_route = 1 AND `plan` = 'sunken_temple' AND `leg` = 3 AND `seq` BETWEEN 744 AND 1275;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 29974
  WHERE @g_st_route = 1 AND `plan` = 'sunken_temple' AND `leg` = 3 AND `seq` BETWEEN 30744 AND 31275;
UPDATE `ai_dungeon_step` SET `seq` = `seq` + 30000
  WHERE @g_st_route = 1 AND `plan` = 'sunken_temple' AND `leg` = 3 AND `seq` BETWEEN 184 AND 1301;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 29984
  WHERE @g_st_route = 1 AND `plan` = 'sunken_temple' AND `leg` = 3 AND `seq` BETWEEN 30184 AND 31301;
-- leg 3 unit rows move 42 seq down (all old rows; every target seq is unused)
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 42
  WHERE @g_st_route = 1 AND `plan` = 'sunken_temple' AND `leg` = 3 AND `seq` BETWEEN 1044 AND 1275;
-- leg 4 seq: old 319 and on move 26 seq down; the ring block goes at 319-344
UPDATE `ai_dungeon_step` SET `seq` = `seq` + 30000
  WHERE @g_st_route = 1 AND `plan` = 'sunken_temple' AND `leg` = 4 AND `seq` BETWEEN 319 AND 569;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 29974
  WHERE @g_st_route = 1 AND `plan` = 'sunken_temple' AND `leg` = 4 AND `seq` BETWEEN 30319 AND 30569;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 26
  WHERE @g_st_route = 1 AND `plan` = 'sunken_temple' AND `leg` = 4 AND `seq` = 569;
-- leg 5 seq: old 310 and on move 16 seq down; the west stairs block goes at 310-325
UPDATE `ai_dungeon_step` SET `seq` = `seq` + 30000
  WHERE @g_st_route = 1 AND `plan` = 'sunken_temple' AND `leg` = 5 AND `seq` BETWEEN 310 AND 494;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 29984
  WHERE @g_st_route = 1 AND `plan` = 'sunken_temple' AND `leg` = 5 AND `seq` BETWEEN 30310 AND 30494;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 16
  WHERE @g_st_route = 1 AND `plan` = 'sunken_temple' AND `leg` = 5 AND `seq` = 494;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 2, 322, 'move', 0, -554.667, 64.000, -53.930, 0, 0, 0, 0, 0, '',
    'west stairs path (on foot)'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 2, 323, 'move', 0, -568.000, 74.933, -53.930, 0, 0, 0, 0, 0, '',
    'west stairs path (on foot)'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 2, 324, 'move', 0, -570.133, 74.667, -53.930, 0, 0, 0, 0, 0, '',
    'west stairs path (on foot)'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 2, 325, 'move', 0, -575.467, 73.333, -53.930, 0, 0, 0, 0, 0, '',
    'west stairs path (on foot)'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 3, 184, 'move', 0, -590.667, 56.000, -69.030, 0, 0, 0, 0, 0, '',
    'way down the west and south stairs on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 3, 185, 'move', 0, -590.667, 54.400, -69.330, 0, 0, 0, 0, 0, '',
    'way down the west and south stairs on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 3, 186, 'move', 0, -589.333, 48.267, -69.330, 0, 0, 0, 0, 0, '',
    'way down the west and south stairs on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 3, 187, 'move', 0, -585.067, 32.000, -69.330, 0, 0, 0, 0, 0, '',
    'way down the west and south stairs on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 3, 188, 'move', 0, -584.267, 30.933, -69.330, 0, 0, 0, 0, 0, '',
    'way down the west and south stairs on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 3, 189, 'move', 0, -570.400, 24.800, -76.530, 0, 0, 0, 0, 0, '',
    'way down the west and south stairs on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 3, 190, 'move', 0, -554.667, 18.400, -88.830, 0, 0, 0, 0, 0, '',
    'way down the west and south stairs on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 3, 191, 'move', 0, -553.600, 18.667, -89.030, 0, 0, 0, 0, 0, '',
    'way down the west and south stairs on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 3, 192, 'move', 0, -552.533, 21.333, -89.030, 0, 0, 0, 0, 0, '',
    'way down the west and south stairs on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 3, 193, 'move', 0, -551.467, 25.067, -89.030, 0, 0, 0, 0, 0, '',
    'way down the west and south stairs on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 3, 194, 'move', 0, -554.667, 26.933, -89.030, 0, 0, 0, 0, 0, '',
    'way down the west and south stairs on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 3, 195, 'move', 0, -514.933, 39.467, -90.830, 0, 0, 0, 0, 0, '',
    'way down the west and south stairs on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 3, 196, 'move', 0, -537.333, 79.467, -90.830, 0, 0, 0, 0, 0, '',
    'way down the west and south stairs on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 3, 197, 'move', 0, -538.400, 81.067, -90.830, 0, 0, 0, 0, 0, '',
    'way down the west and south stairs on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 3, 198, 'move', 0, -540.800, 81.333, -90.830, 0, 0, 0, 0, 0, '',
    'way down the west and south stairs on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 3, 199, 'move', 0, -542.930, 94.310, -90.870, 0, 0, 0, 0, 0, '',
    'way down the west and south stairs on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 3, 760, 'move', 0, -404.000, 11.200, -53.930, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 3, 761, 'move', 0, -453.559, 4.650, -52.947, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 3, 762, 'move', 0, -464.533, 3.200, -52.730, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 3, 763, 'move', 0, -468.800, 3.200, -52.730, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 3, 764, 'move', 0, -490.667, 9.067, -52.730, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 3, 765, 'move', 0, -512.000, 15.200, -52.730, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 3, 766, 'move', 0, -514.133, 16.533, -52.730, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 3, 767, 'move', 0, -528.533, 30.667, -52.730, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 3, 768, 'move', 0, -544.533, 47.200, -52.730, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 3, 769, 'move', 0, -546.933, 50.933, -52.730, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 3, 770, 'move', 0, -552.267, 70.133, -52.730, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 3, 771, 'move', 0, -558.133, 93.067, -52.030, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 3, 772, 'move', 0, -558.400, 94.667, -52.730, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 3, 773, 'move', 0, -558.133, 96.267, -52.030, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 3, 774, 'move', 0, -546.573, 144.885, -53.633, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 3, 775, 'move', 0, -544.180, 154.950, -53.320, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 3, 776, 'move', 0, -490.667, 180.800, -52.730, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 3, 777, 'move', 0, -468.800, 186.667, -52.730, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 3, 778, 'move', 0, -466.133, 186.667, -52.730, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 3, 779, 'move', 0, -464.267, 186.400, -52.730, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 3, 780, 'move', 0, -442.400, 180.800, -52.730, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 3, 781, 'move', 0, -421.870, 175.200, -52.730, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 3, 782, 'move', 0, -418.933, 173.067, -52.730, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 3, 783, 'move', 0, -388.267, 142.667, -52.730, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 3, 784, 'move', 0, -365.067, 114.933, -53.930, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 3, 785, 'move', 0, -362.667, 115.200, -53.930, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 4, 319, 'move', 0, -362.667, 115.200, -53.930, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 4, 320, 'move', 0, -365.067, 114.933, -53.930, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 4, 321, 'move', 0, -388.267, 142.667, -52.730, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 4, 322, 'move', 0, -418.933, 173.067, -52.730, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 4, 323, 'move', 0, -421.870, 175.200, -52.730, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 4, 324, 'move', 0, -442.400, 180.800, -52.730, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 4, 325, 'move', 0, -464.267, 186.400, -52.730, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 4, 326, 'move', 0, -466.133, 186.667, -52.730, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 4, 327, 'move', 0, -468.800, 186.667, -52.730, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 4, 328, 'move', 0, -490.667, 180.800, -52.730, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 4, 329, 'move', 0, -544.180, 154.950, -53.320, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 4, 330, 'move', 0, -546.573, 144.885, -53.633, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 4, 331, 'move', 0, -558.133, 96.267, -52.030, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 4, 332, 'move', 0, -558.400, 94.667, -52.730, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 4, 333, 'move', 0, -558.133, 93.067, -52.030, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 4, 334, 'move', 0, -552.267, 70.133, -52.730, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 4, 335, 'move', 0, -546.933, 50.933, -52.730, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 4, 336, 'move', 0, -544.533, 47.200, -52.730, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 4, 337, 'move', 0, -528.533, 30.667, -52.730, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 4, 338, 'move', 0, -514.133, 16.533, -52.730, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 4, 339, 'move', 0, -512.000, 15.200, -52.730, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 4, 340, 'move', 0, -490.667, 9.067, -52.730, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 4, 341, 'move', 0, -468.800, 3.200, -52.730, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 4, 342, 'move', 0, -464.533, 3.200, -52.730, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 4, 343, 'move', 0, -453.559, 4.650, -52.947, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 4, 344, 'move', 0, -404.000, 11.200, -53.930, 0, 0, 0, 0, 0, '',
    'way round the upper ring on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 5, 310, 'move', 0, -542.930, 94.310, -90.870, 0, 0, 0, 0, 0, '',
    'way down the west and south stairs on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 5, 311, 'move', 0, -540.800, 81.333, -90.830, 0, 0, 0, 0, 0, '',
    'way down the west and south stairs on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 5, 312, 'move', 0, -538.400, 81.067, -90.830, 0, 0, 0, 0, 0, '',
    'way down the west and south stairs on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 5, 313, 'move', 0, -537.333, 79.467, -90.830, 0, 0, 0, 0, 0, '',
    'way down the west and south stairs on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 5, 314, 'move', 0, -514.933, 39.467, -90.830, 0, 0, 0, 0, 0, '',
    'way down the west and south stairs on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 5, 315, 'move', 0, -554.667, 26.933, -89.030, 0, 0, 0, 0, 0, '',
    'way down the west and south stairs on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 5, 316, 'move', 0, -551.467, 25.067, -89.030, 0, 0, 0, 0, 0, '',
    'way down the west and south stairs on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 5, 317, 'move', 0, -552.533, 21.333, -89.030, 0, 0, 0, 0, 0, '',
    'way down the west and south stairs on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 5, 318, 'move', 0, -553.600, 18.667, -89.030, 0, 0, 0, 0, 0, '',
    'way down the west and south stairs on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 5, 319, 'move', 0, -554.667, 18.400, -88.830, 0, 0, 0, 0, 0, '',
    'way down the west and south stairs on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 5, 320, 'move', 0, -570.400, 24.800, -76.530, 0, 0, 0, 0, 0, '',
    'way down the west and south stairs on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 5, 321, 'move', 0, -584.267, 30.933, -69.330, 0, 0, 0, 0, 0, '',
    'way down the west and south stairs on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 5, 322, 'move', 0, -585.067, 32.000, -69.330, 0, 0, 0, 0, 0, '',
    'way down the west and south stairs on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 5, 323, 'move', 0, -589.333, 48.267, -69.330, 0, 0, 0, 0, 0, '',
    'way down the west and south stairs on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 5, 324, 'move', 0, -590.667, 54.400, -69.330, 0, 0, 0, 0, 0, '',
    'way down the west and south stairs on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 5, 325, 'move', 0, -590.667, 56.000, -69.030, 0, 0, 0, 0, 0, '',
    'way down the west and south stairs on foot'
  FROM DUAL WHERE @g_st_route = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'sunken_temple', 2, 327, 'pull', 0, -589.070, 57.870, -67.330, 15, 0, 0, 0, 0, '8318',
    'pull the 8318 wanderer of the leg 6 group 0 pack where it meets the party on the west stairs'
  FROM DUAL WHERE @g_st_route = 1;

COMMIT;
