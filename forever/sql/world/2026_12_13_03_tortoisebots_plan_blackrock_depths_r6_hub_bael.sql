-- blackrock_depths: map 230, 10 legs, 932 steps, 251 pull groups, 937 unit rows
-- Blackrock Depths round-6 plan fix after the eight live segments brd5-a..h (2026-12-12, level 56, AutoCc=0 StandPullPreCc=0
--   StallGuards=1). Rows updated in place, no row count change, idempotent; one transaction.
-- Leg 1 seq 112-123 (brd5-a): the old walk 618.667 -144.267 -> 647.2 -166.933 passed 1-3 yd through group 23 and 14 yd from
--   group 22 and woke the hub. The hub east of the Ring is now pulled west to east: groups 24, 23 and 22 first, then group 19
--   as a stand pull from 647.2 -166.933 (its pack stands 19-22 yd from group 20), then group 20 and group 21 from the path.
-- Leg 1 seq 233-235 (brd5-b): the r5 stand at 600 -10 had no navmesh route from the walked 576 0 point. Group 17 is pulled
--   first (its patrol lane 800477950 passed 13.9 yd from 576 0), then groups 3 and 4 are a stand pull from the walked 576 0.
-- Leg 2 seq 25-30 (brd5-c): the "to" walk ended 2.5 yd from group 0 and the priest died 27 yd back; group 0 and group 1 are
--   stand pulls from the walked hop, and the Blazing Fireguard 20045868 is pulled first from the 618.667 85.333 point.
-- Leg 4 seq 43-44 (brd5-d): the plain pull of group 10 at its pack cost 3 deaths 20-22 yd from group 11 and 12.5 yd from its
--   patrol lane 800477990; group 10 is a stand pull from 640 -27, 43 yd from group 11.
-- Idempotent: every row is keyed by plan, leg and seq. Never edit this file once applied; add a newer migration.
START TRANSACTION;

UPDATE `ai_dungeon_step` SET `kind` = 'pull', `entry` = 0, `x` = 621.170, `y` = -125.360, `z` = -72.400, `radius` = 11.000, `item` = 0, `param` = 0, `flags` = 0, `timeout_s` = 0, `entries` = '8909,8891', `comment` = 'pull group 24 (seq 123 until r6) first: the old walk 618.7 -144.3 -> 647.2 -166.9 went through group 23 and woke the hub (brd5-a step 187)', `door` = 0 WHERE `plan` = 'blackrock_depths' AND `leg` = 1 AND `seq` = 112;
UPDATE `ai_dungeon_step` SET `kind` = 'pull', `entry` = 0, `x` = 633.620, `y` = -155.680, `z` = -70.860, `radius` = 9.000, `item` = 0, `param` = 0, `flags` = 0, `timeout_s` = 0, `entries` = '8892,8891', `comment` = 'pull group 23 (seq 122 until r6), group 24 dead', `door` = 0 WHERE `plan` = 'blackrock_depths' AND `leg` = 1 AND `seq` = 113;
UPDATE `ai_dungeon_step` SET `kind` = 'pull', `entry` = 0, `x` = 660.240, `y` = -155.740, `z` = -73.280, `radius` = 12.000, `item` = 0, `param` = 0, `flags` = 0, `timeout_s` = 0, `entries` = '8909,8892,8891', `comment` = 'pull group 22 (seq 121 until r6), groups 23 and 24 dead', `door` = 0 WHERE `plan` = 'blackrock_depths' AND `leg` = 1 AND `seq` = 114;
UPDATE `ai_dungeon_step` SET `kind` = 'move', `entry` = 0, `x` = 647.200, `y` = -166.933, `z` = -70.731, `radius` = 0.000, `item` = 0, `param` = 0, `flags` = 0, `timeout_s` = 0, `entries` = '', `comment` = 'pull group 19 stand (22.2-29.4 yd), groups 22-24 dead', `door` = 0 WHERE `plan` = 'blackrock_depths' AND `leg` = 1 AND `seq` = 115;
UPDATE `ai_dungeon_step` SET `kind` = 'pull', `entry` = 0, `x` = 648.810, `y` = -191.370, `z` = -75.690, `radius` = 10.000, `item` = 0, `param` = 0, `flags` = 8192, `timeout_s` = 0, `entries` = '8892', `comment` = 'pull group 19 (seq 118 until r6), stand pull from the row before: its pack stands 19-22 yd from group 20 (brd5-a)', `door` = 0 WHERE `plan` = 'blackrock_depths' AND `leg` = 1 AND `seq` = 116;
UPDATE `ai_dungeon_step` SET `kind` = 'move', `entry` = 0, `x` = 647.200, `y` = -166.933, `z` = -70.731, `radius` = 0.000, `item` = 0, `param` = 0, `flags` = 0, `timeout_s` = 0, `entries` = '', `comment` = 'the stand holds; group 20 is pulled from here, group 19 dead', `door` = 0 WHERE `plan` = 'blackrock_depths' AND `leg` = 1 AND `seq` = 117;
UPDATE `ai_dungeon_step` SET `kind` = 'pull', `entry` = 0, `x` = 668.610, `y` = -196.150, `z` = -77.980, `radius` = 9.000, `item` = 0, `param` = 0, `flags` = 0, `timeout_s` = 0, `entries` = '8892,8891', `comment` = 'pull group 20 (seq 119 until r6)', `door` = 0 WHERE `plan` = 'blackrock_depths' AND `leg` = 1 AND `seq` = 118;
UPDATE `ai_dungeon_step` SET `kind` = 'move', `entry` = 0, `x` = 649.333, `y` = -174.667, `z` = -72.065, `radius` = 0.000, `item` = 0, `param` = 0, `flags` = 0, `timeout_s` = 0, `entries` = '', `comment` = 'path', `door` = 0 WHERE `plan` = 'blackrock_depths' AND `leg` = 1 AND `seq` = 119;
UPDATE `ai_dungeon_step` SET `kind` = 'move', `entry` = 0, `x` = 648.267, `y` = -182.667, `z` = -73.931, `radius` = 0.000, `item` = 0, `param` = 0, `flags` = 0, `timeout_s` = 0, `entries` = '', `comment` = 'path', `door` = 0 WHERE `plan` = 'blackrock_depths' AND `leg` = 1 AND `seq` = 120;
UPDATE `ai_dungeon_step` SET `kind` = 'move', `entry` = 0, `x` = 645.469, `y` = -190.105, `z` = -76.370, `radius` = 0.000, `item` = 0, `param` = 0, `flags` = 0, `timeout_s` = 0, `entries` = '', `comment` = 'pull group 21 approach', `door` = 0 WHERE `plan` = 'blackrock_depths' AND `leg` = 1 AND `seq` = 121;
UPDATE `ai_dungeon_step` SET `kind` = 'pull', `entry` = 0, `x` = 652.750, `y` = -228.850, `z` = -83.170, `radius` = 11.000, `item` = 0, `param` = 0, `flags` = 0, `timeout_s` = 0, `entries` = '8892,8891', `comment` = 'pull group 21 (seq 120 until r6)', `door` = 0 WHERE `plan` = 'blackrock_depths' AND `leg` = 1 AND `seq` = 122;
UPDATE `ai_dungeon_step` SET `kind` = 'move', `entry` = 0, `x` = 647.200, `y` = -166.933, `z` = -70.731, `radius` = 0.000, `item` = 0, `param` = 0, `flags` = 0, `timeout_s` = 0, `entries` = '', `comment` = 'path back north to the seq 124 point, the hub cleared', `door` = 0 WHERE `plan` = 'blackrock_depths' AND `leg` = 1 AND `seq` = 123;
UPDATE `ai_dungeon_step` SET `kind` = 'pull', `entry` = 0, `x` = 542.420, `y` = 31.460, `z` = -70.610, `radius` = 7.000, `item` = 0, `param` = 0, `flags` = 0, `timeout_s` = 0, `entries` = '8910', `comment` = 'pull group 17 (seq 235 in r5) first: its patrol lane 800477950 passed 13.9 yd from the 576 0 stand; the r5 stand 600 -10 had no navmesh route (brd5-b step 307)', `door` = 0 WHERE `plan` = 'blackrock_depths' AND `leg` = 1 AND `seq` = 233;
UPDATE `ai_dungeon_step` SET `kind` = 'move', `entry` = 0, `x` = 576.000, `y` = 0.000, `z` = -70.198, `radius` = 0.000, `item` = 0, `param` = 0, `flags` = 0, `timeout_s` = 0, `entries` = '', `comment` = 'stand for groups 3 and 4 (34.0-41.8 yd), group 17 dead; the walked leg 2 seq 23 point', `door` = 0 WHERE `plan` = 'blackrock_depths' AND `leg` = 1 AND `seq` = 234;
UPDATE `ai_dungeon_step` SET `kind` = 'pull', `entry` = 0, `x` = 601.830, `y` = 27.180, `z` = -73.270, `radius` = 17.000, `item` = 0, `param` = 0, `flags` = 8192, `timeout_s` = 0, `entries` = '8892,8894,8893,8895,8921', `comment` = 'pull groups 3 and 4 (seq 234 in r5), stand pull from the row before (brd4-b, brd5-b)', `door` = 0 WHERE `plan` = 'blackrock_depths' AND `leg` = 1 AND `seq` = 235;
UPDATE `ai_dungeon_step` SET `kind` = 'move', `entry` = 0, `x` = 618.667, `y` = 85.333, `z` = -73.665, `radius` = 0.000, `item` = 0, `param` = 0, `flags` = 0, `timeout_s` = 0, `entries` = '', `comment` = 'stand for the Blazing Fireguard 20045868: its lane 800458680 passes 20.6 yd; pulled before groups 0-2 (brd5-c)', `door` = 0 WHERE `plan` = 'blackrock_depths' AND `leg` = 2 AND `seq` = 25;
UPDATE `ai_dungeon_step` SET `kind` = 'pull', `entry` = 0, `x` = 668.740, `y` = 126.320, `z` = -73.310, `radius` = 7.000, `item` = 0, `param` = 0, `flags` = 8192, `timeout_s` = 0, `entries` = '8910', `comment` = 'the Blazing Fireguard patrol 20045868 (lane 800458680; seq 30 until r6), stand pull from the row before', `door` = 0 WHERE `plan` = 'blackrock_depths' AND `leg` = 2 AND `seq` = 26;
UPDATE `ai_dungeon_step` SET `kind` = 'move', `entry` = 0, `x` = 626.800, `y` = 102.000, `z` = -73.730, `radius` = 0.000, `item` = 0, `param` = 0, `flags` = 0, `timeout_s` = 0, `entries` = '', `comment` = 'pull group 0 stand (24.9-29.6 yd): the old to walk ended 2.5 yd from group 0 and the priest died 27 yd back (brd5-c step 466)', `door` = 0 WHERE `plan` = 'blackrock_depths' AND `leg` = 2 AND `seq` = 27;
UPDATE `ai_dungeon_step` SET `kind` = 'pull', `entry` = 0, `x` = 638.380, `y` = 126.360, `z` = -73.790, `radius` = 9.000, `item` = 0, `param` = 0, `flags` = 8192, `timeout_s` = 0, `entries` = '8894,8895,8892,8893', `comment` = 'pull group 0 (seq 27 until r6), stand pull from the row before', `door` = 0 WHERE `plan` = 'blackrock_depths' AND `leg` = 2 AND `seq` = 28;
UPDATE `ai_dungeon_step` SET `kind` = 'move', `entry` = 0, `x` = 636.745, `y` = 122.286, `z` = -73.803, `radius` = 0.000, `item` = 0, `param` = 0, `flags` = 0, `timeout_s` = 0, `entries` = '', `comment` = 'pull group 1 stand (23.1-25.7 yd), group 0 dead', `door` = 0 WHERE `plan` = 'blackrock_depths' AND `leg` = 2 AND `seq` = 29;
UPDATE `ai_dungeon_step` SET `kind` = 'pull', `entry` = 0, `x` = 648.510, `y` = 143.650, `z` = -73.870, `radius` = 7.000, `item` = 0, `param` = 0, `flags` = 8192, `timeout_s` = 0, `entries` = '8921', `comment` = 'pull group 1 (seq 28 until r6), stand pull: its plain pull stood 17-22 yd from group 2, which joined and wiped the party (brd5-c step 469)', `door` = 0 WHERE `plan` = 'blackrock_depths' AND `leg` = 2 AND `seq` = 30;
UPDATE `ai_dungeon_step` SET `kind` = 'move', `entry` = 0, `x` = 640.000, `y` = -27.000, `z` = -73.500, `radius` = 0.000, `item` = 0, `param` = 0, `flags` = 0, `timeout_s` = 0, `entries` = '', `comment` = 'pull group 10 stand (24.1-31.3 yd), 43 yd from group 11 and 37.6 yd from its patrol lane 800477990: the plain pull at the pack cost 3 deaths (brd5-d step 540)', `door` = 0 WHERE `plan` = 'blackrock_depths' AND `leg` = 4 AND `seq` = 43;
UPDATE `ai_dungeon_step` SET `kind` = 'pull', `entry` = 0, `x` = 667.570, `y` = -29.290, `z` = -73.420, `radius` = 10.000, `item` = 0, `param` = 0, `flags` = 8192, `timeout_s` = 0, `entries` = '8893,8895,8894', `comment` = 'pull group 10, stand pull from the row before (brd5-d)', `door` = 0 WHERE `plan` = 'blackrock_depths' AND `leg` = 4 AND `seq` = 44;

DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'blackrock_depths' AND `leg` = 1 AND `seq` >= 112 AND `seq` <= 123;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'blackrock_depths' AND `leg` = 1 AND `seq` >= 233 AND `seq` <= 235;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'blackrock_depths' AND `leg` = 2 AND `seq` >= 26 AND `seq` <= 30;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) VALUES
('blackrock_depths', 1, 112, 0, 8909, 621.573, -127.696, -72.604, 'pack', ''),
('blackrock_depths', 1, 112, 1, 8891, 626.673, -125.045, -72.793, 'pack', ''),
('blackrock_depths', 1, 112, 2, 8909, 616.278, -125.476, -71.670, 'pack', ''),
('blackrock_depths', 1, 112, 3, 8891, 620.166, -123.232, -72.540, 'pack', ''),
('blackrock_depths', 1, 113, 0, 8892, 635.626, -156.738, -71.060, 'pack', ''),
('blackrock_depths', 1, 113, 1, 8891, 635.098, -158.922, -70.962, 'pack', ''),
('blackrock_depths', 1, 113, 2, 8891, 634.132, -153.048, -70.703, 'pack', ''),
('blackrock_depths', 1, 113, 3, 8891, 632.435, -154.188, -70.705, 'pack', ''),
('blackrock_depths', 1, 113, 4, 8891, 630.827, -155.526, -70.870, 'pack', ''),
('blackrock_depths', 1, 114, 0, 8909, 660.673, -161.784, -73.726, 'pack', ''),
('blackrock_depths', 1, 114, 1, 8909, 657.746, -156.779, -72.980, 'pack', ''),
('blackrock_depths', 1, 114, 2, 8892, 663.407, -154.398, -73.773, 'pack', ''),
('blackrock_depths', 1, 114, 3, 8891, 659.148, -150.016, -72.652, 'pack', ''),
('blackrock_depths', 1, 116, 0, 8892, 648.608, -195.776, -76.317, 'pack', ''),
('blackrock_depths', 1, 116, 1, 8892, 649.799, -188.490, -75.118, 'pack', ''),
('blackrock_depths', 1, 116, 2, 8892, 648.020, -189.836, -75.638, 'pack', ''),
('blackrock_depths', 1, 118, 0, 8892, 666.733, -198.565, -78.186, 'pack', ''),
('blackrock_depths', 1, 118, 1, 8892, 668.841, -197.608, -78.192, 'pack', ''),
('blackrock_depths', 1, 118, 2, 8892, 670.192, -196.127, -78.056, 'pack', ''),
('blackrock_depths', 1, 118, 3, 8891, 668.684, -192.317, -77.477, 'pack', ''),
('blackrock_depths', 1, 122, 0, 8892, 658.197, -230.126, -83.221, 'pack', ''),
('blackrock_depths', 1, 122, 1, 8891, 655.143, -233.742, -83.542, 'pack', ''),
('blackrock_depths', 1, 122, 2, 8891, 650.114, -224.158, -82.614, 'pack', ''),
('blackrock_depths', 1, 122, 3, 8892, 647.553, -227.379, -83.319, 'pack', ''),
('blackrock_depths', 1, 233, 0, 8910, 542.424, 31.463, -70.612, 'pack', ''),
('blackrock_depths', 1, 235, 0, 8892, 604.827, 30.090, -73.614, 'pack', ''),
('blackrock_depths', 1, 235, 1, 8894, 600.469, 29.536, -73.151, 'pack', ''),
('blackrock_depths', 1, 235, 2, 8893, 605.628, 25.345, -73.674, 'pack', ''),
('blackrock_depths', 1, 235, 3, 8895, 597.316, 26.420, -72.746, 'pack', ''),
('blackrock_depths', 1, 235, 4, 8893, 600.897, 24.485, -73.171, 'pack', ''),
('blackrock_depths', 1, 235, 5, 8921, 608.963, 13.157, -74.023, 'pack', ''),
('blackrock_depths', 2, 26, 0, 8910, 668.742, 126.317, -73.312, 'pack', ''),
('blackrock_depths', 2, 28, 0, 8894, 638.245, 124.286, -73.786, 'pack', ''),
('blackrock_depths', 2, 28, 1, 8895, 641.760, 124.362, -73.786, 'pack', ''),
('blackrock_depths', 2, 28, 2, 8892, 634.845, 125.570, -73.786, 'pack', ''),
('blackrock_depths', 2, 28, 3, 8893, 640.099, 127.803, -73.786, 'pack', ''),
('blackrock_depths', 2, 28, 4, 8893, 636.962, 129.764, -73.786, 'pack', ''),
('blackrock_depths', 2, 30, 0, 8921, 647.963, 142.464, -73.869, 'pack', ''),
('blackrock_depths', 2, 30, 1, 8921, 649.059, 144.845, -73.870, 'pack', '');

COMMIT;
