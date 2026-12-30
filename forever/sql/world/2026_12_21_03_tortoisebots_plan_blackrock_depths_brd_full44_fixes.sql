-- blackrock_depths: map 230, 10 legs, 937 steps, 248 pull groups, 933 unit rows
-- Blackrock Depths, the live fixes of run brd-full44-1221-1855 (TBF #1265) as one migration. Never edit once applied.
--  1. Leg 1 seq 115 (stand of the group 19 pull, global 189): 647.200 -166.933 -70.731 -> 656.000 -166.000 -69.300. The old stand has no line of
--     sight to group 19's 8892 (spawns ~649 -190 -75; the run paused at 190, 20.4 yd). PROVED LIVE in brd-full44-1221-1855 and run 44b (190 passed
--     in both). One guarded UPDATE of x, y, z and the comment (guard on the old point); no step moves.
--  2. Leg 2 seq 31-41, Waterys's 479-480 design: group 2 is pulled FIRST and group 5 SECOND, both as NoWalk stand pulls from the shared patrol
--     stand 640.500 136.000 -73.800 (before: group 5 first from 642 146, group 2 from 648 128; the plain group 2 pull after the patrol-gate
--     timeout brought group 5 along and wiped at 479). Group 4 keeps its stand and pull. Each pull keeps its rest before it (31, 34, 37) and its
--     own param and fight-back bits; group 2's pull gains StandPullNoWalk (16777216). Step count unchanged (11 rows from seq 31); the pull rows
--     and their unit rows swap seqs (group 2 units 36 -> 33, group 5 units 33 -> 36). Leg 2 from seq 31 is written whole (units first), so a
--     replay lands on the same rows. PROVED LIVE in brd-full44-1221-1855 (479-485, 0 deaths, 0 wipes; the run's fix2 had the same order and
--     stand on its older leg 2 rows).
-- Not included: the run's later fix files (684 and on) are not proved.
START TRANSACTION;
UPDATE `ai_dungeon_step` SET `x` = 656.000, `y` = -166.000, `z` = -69.300,
  `comment` = 'pull group 19 stand (22.2-29.4 yd); moved to 656 -166 -69.3: 647.2 -166.9 had no LOS to 8892 (brd-full44-1221-1855 fix1, step 190)'
  WHERE `plan` = 'blackrock_depths' AND `leg` = 1 AND `seq` = 115 AND `kind` = 'move'
    AND ABS(`x` - 647.200) < 0.05 AND ABS(`y` - (-166.933)) < 0.05 AND ABS(`z` - (-70.731)) < 0.05;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'blackrock_depths' AND `leg` = 2 AND `seq` >= 31;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'blackrock_depths' AND `leg` = 2 AND `seq` >= 31;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`, `door`) VALUES
('blackrock_depths', 2, 31, 'rest', 0, 636.745, 122.286, -73.803, 0.000, 0, 0, 1048576, 0, '', 'group 2 fight point (r18): rest full; group 2 is pulled first', 0),
('blackrock_depths', 2, 32, 'move', 0, 640.500, 136.000, -73.800, 0.000, 0, 0, 0, 0, '', 'pull group 2 stand (brd-full44-1221-1855 fix2, Waterys design): the shared patrol stand 640.5 136, NoWalk', 0),
('blackrock_depths', 2, 33, 'pull', 0, 669.120, 136.160, -73.310, 10.000, 0, 15, 83894400, 0, '8894,8893,8895', 'pull group 2 (patrol formation 20047786, path 800477860) FIRST: NoWalk stand pull from 640.5 136, fought back at 636.7 122.3; way clearance 15', 0),
('blackrock_depths', 2, 34, 'rest', 0, 636.745, 122.286, -73.803, 0.000, 0, 0, 1048576, 0, '', 'group 5 fight point (brd-full44-1221-1855 fix2): rest full after group 2', 0),
('blackrock_depths', 2, 35, 'move', 0, 640.500, 136.000, -73.800, 0.000, 0, 0, 0, 0, '', 'pull group 5 stand (brd-full44-1221-1855 fix2, Waterys design): the shared patrol stand 640.5 136, NoWalk', 0),
('blackrock_depths', 2, 36, 'pull', 0, 663.630, 197.130, -72.100, 11.000, 0, 30, 83894400, 0, '8895,8893,8892,8894', 'pull group 5 (patrol formation 20090658, path 800906580) SECOND: NoWalk stand pull from 640.5 136, fought back at 636.7 122.3; way clearance 30', 0),
('blackrock_depths', 2, 37, 'rest', 0, 636.745, 122.286, -73.803, 0.000, 0, 0, 1048576, 0, '', 'group 4 fight point (r19): rest full; the group 4 pull fights back here', 0),
('blackrock_depths', 2, 38, 'move', 0, 674.000, 129.000, -73.300, 0.000, 0, 0, 0, 0, '', 'pull group 4 stand (r19): 19.9-24.0 yd from its lap 800477810 (node 4), 29+ yd from group 5''s lap 800906580', 0),
('blackrock_depths', 2, 39, 'pull', 0, 730.740, 159.830, -72.270, 10.000, 0, 15, 67117184, 0, '8894,8893,8895,8892', 'pull group 4 (patrol formation 20047781, path 800477810): stand pull from the r19 stand, fought back at 636.7 122.3 (r19); way clearance 15', 0),
('blackrock_depths', 2, 40, 'move', 0, 689.186, 187.637, -72.075, 0.000, 0, 0, 0, 0, '', 'approach path', 0),
('blackrock_depths', 2, 41, 'boss', 9016, 702.416, 184.462, -71.988, 0.000, 0, 0, 0, 0, '', 'boss', 0);
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) VALUES
('blackrock_depths', 2, 33, 0, 8894, 666.015, 138.885, -73.314, 'pack', ''),
('blackrock_depths', 2, 33, 1, 8893, 668.086, 137.350, -73.314, 'pack', ''),
('blackrock_depths', 2, 33, 2, 8895, 668.276, 135.126, -73.314, 'pack', ''),
('blackrock_depths', 2, 33, 3, 8893, 670.624, 135.459, -73.314, 'pack', ''),
('blackrock_depths', 2, 33, 4, 8894, 672.606, 134.002, -73.314, 'pack', ''),
('blackrock_depths', 2, 36, 0, 8895, 664.806, 195.915, -72.118, 'pack', ''),
('blackrock_depths', 2, 36, 1, 8893, 666.312, 201.408, -72.062, 'pack', ''),
('blackrock_depths', 2, 36, 2, 8892, 664.427, 198.963, -72.068, 'pack', ''),
('blackrock_depths', 2, 36, 3, 8894, 662.061, 195.760, -72.116, 'pack', ''),
('blackrock_depths', 2, 36, 4, 8893, 660.530, 193.589, -72.147, 'pack', ''),
('blackrock_depths', 2, 39, 0, 8894, 728.826, 155.449, -72.294, 'pack', ''),
('blackrock_depths', 2, 39, 1, 8893, 730.246, 158.012, -72.281, 'pack', ''),
('blackrock_depths', 2, 39, 2, 8895, 729.238, 160.809, -72.243, 'pack', ''),
('blackrock_depths', 2, 39, 3, 8892, 732.025, 161.222, -72.264, 'pack', ''),
('blackrock_depths', 2, 39, 4, 8892, 733.370, 163.649, -72.252, 'pack', ''),
('blackrock_depths', 2, 41, 0, 9016, 702.416, 184.462, -71.988, 'boss', '');
COMMIT;
