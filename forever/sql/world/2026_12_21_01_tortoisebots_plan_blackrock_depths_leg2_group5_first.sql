-- blackrock_depths: map 230, 10 legs, 937 steps, 248 pull groups, 933 unit rows
-- Blackrock Depths leg 2 (TBF #1265, runs 39-43): group 5 is pulled FIRST, before groups 2 and 4, from its own stand, and the
-- 480 stand is at 642.000 146.000. Folds the live edits brd-r17, r18, r19, r20, r29a, brd-full39 fix2 and brd-476-481-1220 into
-- the plan, so a run needs no live edit for steps 476-481. The 12_20_11 migration guarded run 39's live row and matches nothing
-- on the committed rows; this one rewrites leg 2 from seq 31 on whole (units first), so it is idempotent on the committed
-- state and on a plan that already carries the live chain.
-- Proved on the live runs (r17-r20, run 39 fix2, runs 40-43): the order group 5 (seq 33), group 2 (36), group 4 (39); the rest
--   rows at 636.745 122.286 (31, 34, 37); the stands 642 146 / 648 128 / 674 129; param 30 on group 5, 15 on groups 2 and 4.
-- Design, not proved live (480 wiped in runs 39, 40, 42a, 42b, 43a, 43b, all 5 killed by Anvilrage Soldier 8893): the group 5
--   pull also carries StandPullNoWalk (16777216) with its StandPullFightBack: the tanks died at 658-665 147-155, 17-22 yd east
--   of the stand, i.e. they walked toward the lap node 5 and fought in the pack's way. With no walk the pull is shot from the
--   stand (node 5 is 20.5 yd from it, in the 28.5 yd shot) and the party fights back at 636.7 122.3.
-- Steps +5 (seq 31 rest, 34 rest, 37 rest, 38 move stand; group 5 stand 32 is the old group 2 stand row moved): leg 2 37 -> 42 rows, pull groups and
--   unit rows unchanged. One transaction; never edit once applied.
START TRANSACTION;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'blackrock_depths' AND `leg` = 2 AND `seq` >= 31;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'blackrock_depths' AND `leg` = 2 AND `seq` >= 31;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`, `door`) VALUES
('blackrock_depths', 2, 31, 'rest', 0, 636.745, 122.286, -73.803, 0.000, 0, 0, 1048576, 0, '', 'group 2 fight point (r18): rest full; the group 2 pull fights back here, 41+ yd from group 5''s lap', 0),
('blackrock_depths', 2, 32, 'move', 0, 642.000, 146.000, -73.800, 0.000, 0, 0, 0, 0, '', 'pull group 5 stand (fix2 brd-full39-1220-0002): 25 yd from group 2 spawns (was 20.3), 20.5 yd from lap node 5', 0),
('blackrock_depths', 2, 33, 'pull', 0, 663.630, 197.130, -72.100, 11.000, 0, 30, 83894400, 0, '8895,8893,8892,8894', 'pull group 5 (patrol formation 20090658, path 800906580) FIRST: stand pull from 642 146, no walk to the lap (480: tanks died 20 yd east of the stand), fought back at 636.7 122.3; way clearance 30', 0),
('blackrock_depths', 2, 34, 'rest', 0, 636.745, 122.286, -73.803, 0.000, 0, 0, 1048576, 0, '', 'group 2 fight point after group 5 (r20): rest full before the group 2 pull', 0),
('blackrock_depths', 2, 35, 'move', 0, 648.000, 128.000, -73.800, 0.000, 0, 0, 0, 0, '', 'pull group 2 stand (r17): group 2 patrols 669 136 <-> 695 173; its near end is 22-26 yd from here, in the 28.5 yd shot', 0),
('blackrock_depths', 2, 36, 'pull', 0, 669.120, 136.160, -73.310, 10.000, 0, 15, 67117184, 0, '8894,8893,8895', 'pull group 2 (patrol formation 20047786, path 800477860): stand pull from 648 128, fought back at 636.7 122.3 (r18); way clearance 15 (r17)', 0),
('blackrock_depths', 2, 37, 'rest', 0, 636.745, 122.286, -73.803, 0.000, 0, 0, 1048576, 0, '', 'group 4 fight point (r19): rest full; the group 4 pull fights back here', 0),
('blackrock_depths', 2, 38, 'move', 0, 674.000, 129.000, -73.300, 0.000, 0, 0, 0, 0, '', 'pull group 4 stand (r19): 19.9-24.0 yd from its lap 800477810 (node 4), 29+ yd from group 5''s lap 800906580', 0),
('blackrock_depths', 2, 39, 'pull', 0, 730.740, 159.830, -72.270, 10.000, 0, 15, 67117184, 0, '8894,8893,8895,8892', 'pull group 4 (patrol formation 20047781, path 800477810): stand pull from the r19 stand, fought back at 636.7 122.3 (r19); way clearance 15', 0),
('blackrock_depths', 2, 40, 'move', 0, 689.186, 187.637, -72.075, 0.000, 0, 0, 0, 0, '', 'approach path', 0),
('blackrock_depths', 2, 41, 'boss', 9016, 702.416, 184.462, -71.988, 0.000, 0, 0, 0, 0, '', 'boss', 0);
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) VALUES
('blackrock_depths', 2, 33, 0, 8895, 664.806, 195.915, -72.118, 'pack', ''),
('blackrock_depths', 2, 33, 1, 8893, 666.312, 201.408, -72.062, 'pack', ''),
('blackrock_depths', 2, 33, 2, 8892, 664.427, 198.963, -72.068, 'pack', ''),
('blackrock_depths', 2, 33, 3, 8894, 662.061, 195.760, -72.116, 'pack', ''),
('blackrock_depths', 2, 33, 4, 8893, 660.530, 193.589, -72.147, 'pack', ''),
('blackrock_depths', 2, 36, 0, 8894, 666.015, 138.885, -73.314, 'pack', ''),
('blackrock_depths', 2, 36, 1, 8893, 668.086, 137.350, -73.314, 'pack', ''),
('blackrock_depths', 2, 36, 2, 8895, 668.276, 135.126, -73.314, 'pack', ''),
('blackrock_depths', 2, 36, 3, 8893, 670.624, 135.459, -73.314, 'pack', ''),
('blackrock_depths', 2, 36, 4, 8894, 672.606, 134.002, -73.314, 'pack', ''),
('blackrock_depths', 2, 39, 0, 8894, 728.826, 155.449, -72.294, 'pack', ''),
('blackrock_depths', 2, 39, 1, 8893, 730.246, 158.012, -72.281, 'pack', ''),
('blackrock_depths', 2, 39, 2, 8895, 729.238, 160.809, -72.243, 'pack', ''),
('blackrock_depths', 2, 39, 3, 8892, 732.025, 161.222, -72.264, 'pack', ''),
('blackrock_depths', 2, 39, 4, 8892, 733.370, 163.649, -72.252, 'pack', ''),
('blackrock_depths', 2, 41, 0, 9016, 702.416, 184.462, -71.988, 'boss', '');
COMMIT;
