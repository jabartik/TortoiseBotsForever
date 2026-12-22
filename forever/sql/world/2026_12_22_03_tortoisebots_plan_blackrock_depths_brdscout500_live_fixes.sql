-- blackrock_depths: map 230, 10 legs, 953 steps, 253 pull groups, 959 unit rows
-- Blackrock Depths leg 5 (TBF #1265, run brdscout500-1222-0916 fix2 at step 620, proved live): seq 24
-- (955 -325 -49.85) has no navmesh floor at that height and seq 25 (955 -270 -49.85) stands on a patch no path
-- reaches. Both moves become no-op moves at the seq 23 point 895.2 -326.667 -49.398. The 8900 Arcanasmith pack pull
-- (old seq 27) goes before the north 8902 pack pull (old seq 26), as run 46 took the 8900 pack first from that point;
-- the two pull rows swap seq 26 and 27 with their six unit rows each. Leg 5 seq 24-27 and the seq 26/27 unit rows are
-- rewritten by DELETE + INSERT, no seq UPDATE; every count stays the same. Never edit once applied.
START TRANSACTION;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'blackrock_depths' AND `leg` = 5 AND `seq` BETWEEN 24 AND 27;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'blackrock_depths' AND `leg` = 5 AND `seq` BETWEEN 24 AND 27;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `flags`, `timeout_s`, `entries`, `comment`, `vendor`, `vendor_item`, `vendor_count`, `object_state`) VALUES
('blackrock_depths', 5, 24, 'move', 0, 895.2, -326.667, -49.398, 0.000, 0, 0, 0, 0, 0, '', 'fx-brdscout500-s620: was 955 -325 -49.85 (off floor); holds the seq 23 point', 0, 0, 0, 0),
('blackrock_depths', 5, 25, 'move', 0, 895.2, -326.667, -49.398, 0.000, 0, 0, 0, 0, 0, '', 'fx-brdscout500-s620: was 955 -270 -49.85 (no path to it); holds the seq 23 point', 0, 0, 0, 0),
('blackrock_depths', 5, 26, 'pull', 0, 933.6, -287.9, -49.85, 9.000, 0, 0, 0, 0, 0, '8900,8902,8898,8911', 'fx-brdscout500-s620: 8900 pack first (from the seq 23 point, as run 46); the north pack next', 0, 0, 0, 0),
('blackrock_depths', 5, 27, 'pull', 0, 933.663, -258.504, -49.853, 18.000, 0, 0, 0, 0, 0, '8902,8899,8920', 'fx-brdscout500-s620: north 8902 pack after the 8900 pack (same floor patch, 29 yd)', 0, 0, 0, 0);
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) VALUES
('blackrock_depths', 5, 26, 0, 8900, 936.359, -285.072, -49.853, 'pack', ''),
('blackrock_depths', 5, 26, 1, 8900, 929.067, -287.174, -49.853, 'pack', ''),
('blackrock_depths', 5, 26, 2, 8902, 931.065, -289.693, -49.853, 'pack', ''),
('blackrock_depths', 5, 26, 3, 8902, 931.526, -284.472, -49.853, 'pack', ''),
('blackrock_depths', 5, 26, 4, 8898, 939.377, -288.623, -49.855, 'pack', ''),
('blackrock_depths', 5, 26, 5, 8911, 934.519, -292.655, -49.861, 'pack', ''),
('blackrock_depths', 5, 27, 0, 8902, 935.763, -246.896, -50.114, 'pack', ''),
('blackrock_depths', 5, 27, 1, 8902, 933.663, -258.504, -49.853, 'pack', ''),
('blackrock_depths', 5, 27, 2, 8902, 929.761, -256.317, -49.853, 'pack', ''),
('blackrock_depths', 5, 27, 3, 8899, 927.385, -260.026, -49.853, 'pack', ''),
('blackrock_depths', 5, 27, 4, 8899, 940.441, -246.455, -50.251, 'pack', ''),
('blackrock_depths', 5, 27, 5, 8920, 934.78, -242.939, -50.224, 'pack', '');
COMMIT;
