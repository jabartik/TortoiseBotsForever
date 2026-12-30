-- blackrock_depths: map 230, 10 legs, 942 steps, 250 pull groups, 947 unit rows
-- Blackrock Depths leg 1 (TBF #1265, run brd-full44-1221-1855 WIPE #1, step 325): the group 46 patrol 20045875
--   (Anvilrage Officer 8895 + 8893/8894/8892, lane 800458750, W end 660.885 -51.949) passed 7.4 yd from the
--   leg 1 walk at 661.333 -64.000 and 14.3 yd from 647.711 -46.438, so the pack walked into the party before
--   its plain pull at seq 250 (it joins the fight; all 5 died at 641-668 -48..-79). Pull group 46 first,
--   right after the group 8 (8921) pull, as a stand pull from 637.966 -53.186 -73.870 (23.0 yd from lane
--   800458750, its W end 22.9 yd in shot; group 10 35.6 yd, group 11 lane 40.3 yd), then walk the old route
--   with group 46 dead. The old route/pull seq 244-251 are replaced whole (seq 252+ unchanged); counts
--   unchanged by this file (942 steps, 250 pull groups, 947 unit rows); one transaction; idempotent.
START TRANSACTION;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'blackrock_depths' AND `leg` = 1 AND `seq` BETWEEN 244 AND 251;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'blackrock_depths' AND `leg` = 1 AND `seq` BETWEEN 244 AND 251;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`, `door`) VALUES
('blackrock_depths', 1, 244, 'move', 0, 637.966, -53.186, -73.870, 0.000, 0, 0, 0, 0, '', 'pull group 46 stand (brd-full44 wipe at step 325): 23.0 yd from lane 800458750, its W end 22.9 yd in shot; old 661.333 -64 passed 7.4 yd from it', 0),
('blackrock_depths', 1, 245, 'pull', 0, 695.890, -93.970, -71.390, 9.000, 0, 0, 8192, 0, '8892,8894,8895,8893', 'pull group 46 (patrol 20045875, lane 800458750) first: stand pull from seq 244, before the old walk crossed its lane', 0),
('blackrock_depths', 1, 246, 'move', 0, 647.711, -46.438, -73.111, 0.000, 0, 0, 0, 0, '', 'path', 0),
('blackrock_depths', 1, 247, 'move', 0, 661.333, -64.000, -72.865, 0.000, 0, 0, 0, 0, '', 'path (group 46 dead)', 0),
('blackrock_depths', 1, 248, 'move', 0, 672.500, -94.000, -71.389, 0.000, 0, 0, 0, 0, '', 'pull group 45 approach', 0),
('blackrock_depths', 1, 249, 'pull', 0, 679.540, -124.350, -72.070, 9.000, 0, 0, 0, 0, '8893,8895,8894', 'pull group 45', 0),
('blackrock_depths', 1, 250, 'move', 0, 676.000, -94.000, -71.500, 0.000, 0, 0, 0, 0, '', 'path', 0),
('blackrock_depths', 1, 251, 'pull', 0, 735.520, -114.780, -71.890, 12.000, 0, 0, 0, 0, '8893,8895,8894,8892', 'pull group 47', 0);
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) VALUES
('blackrock_depths', 1, 245, 0, 8892, 692.640, -95.869, -71.416, 'pack', ''),
('blackrock_depths', 1, 245, 1, 8894, 694.594, -94.506, -71.397, 'pack', ''),
('blackrock_depths', 1, 245, 2, 8895, 697.116, -95.463, -71.409, 'pack', ''),
('blackrock_depths', 1, 245, 3, 8893, 696.590, -92.678, -71.371, 'pack', ''),
('blackrock_depths', 1, 245, 4, 8893, 698.499, -91.315, -71.352, 'pack', ''),
('blackrock_depths', 1, 249, 0, 8893, 682.052, -123.109, -72.038, 'pack', ''),
('blackrock_depths', 1, 249, 1, 8893, 680.856, -127.272, -72.055, 'pack', ''),
('blackrock_depths', 1, 249, 2, 8893, 679.429, -124.626, -72.070, 'pack', ''),
('blackrock_depths', 1, 249, 3, 8895, 678.689, -121.644, -72.072, 'pack', ''),
('blackrock_depths', 1, 249, 4, 8894, 676.695, -125.100, -72.102, 'pack', ''),
('blackrock_depths', 1, 251, 0, 8893, 733.265, -108.619, -71.761, 'pack', ''),
('blackrock_depths', 1, 251, 1, 8895, 734.342, -115.562, -71.869, 'pack', ''),
('blackrock_depths', 1, 251, 2, 8894, 734.991, -118.049, -71.924, 'pack', ''),
('blackrock_depths', 1, 251, 3, 8892, 736.664, -116.583, -71.938, 'pack', ''),
('blackrock_depths', 1, 251, 4, 8893, 738.351, -115.109, -71.953, 'pack', '');
COMMIT;
