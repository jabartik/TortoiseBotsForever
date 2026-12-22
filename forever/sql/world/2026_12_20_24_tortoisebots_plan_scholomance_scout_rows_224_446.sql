-- scholomance: map 289, 11 legs, 726 steps, 145 pull groups, 405 unit rows
-- Scholomance plan rows for the scout stops 224-446 (TBF #1265, scout 250 and full run 3, 2026-12-21). DESIGNS, NOT LIVE-PROVED: the rows follow the plan's own patterns
-- (split pulls two at a time, stand pulls with a fight point away from the next pack, a lone patroller first, a rest before every stand). Sight from the new stands is
-- not proven offline; the run's own 'cannot be shot from the stand' pause is the net. Leg 2 from seq 8, leg 3 from seq 37 and leg 4 from seq 41 are replaced by delete
-- and insert (never UPDATE seq), so a replay lands on the same rows. Never edit once applied. Rows before -> after, per spot:
-- 1. Step 224, leg 2 seq 8 (four Students 10475 aggroed together, 5 deaths, wipe). Before:
--   8 pull 142.4 67.3 103.3 p0 f0 [10475]
--    After: rest F, stand 141.1 51.7, stand pull of the pair 951+952 (fought back at F 149.3 42.7), rest, stand, stand pull of 956 alone. The north Students (124-136 80-87) are 30+ yd off the stand.
--   8 rest 149.3 42.7 102.1 p0 f1048576 []
--   9 move 141.1 51.7 102.9 p0 f0 []
--   10 pull 143.7 66.6 103.3 p30 f67117056 [10475]
--   11 rest 149.3 42.7 102.1 p0 f1048576 []
--   12 move 141.1 51.7 102.9 p0 f0 []
--   13 pull 139.8 68.6 103.2 p30 f67117056 [10475]
-- 2. Step 246, leg 2 seq 38 (the walk back met respawned groups 4, 8+9, the Risen Guard and Acolyte walkers and group 10 around the stand 234.4 21.3, 9 deaths). Before: moves 32-37 then
--   32 move 254.9 45.6 117.3 p0 f0 []
--   38 pull 231.4 -0.6 115.8 p0 f8192 [10471,10470]
--    After: 14 rows before the walk back (rest 259.2 64.0, stand pulls of group 4, groups 8+9, the Risen Guard walker, wait_clear, group 10; a dead pack is skipped).
--   39 pull 240.7 49.9 115.8 p30 f67117056 [10471,10470,10499]
--   42 pull 240.2 28.9 115.8 p30 f16785408 [10471,10470]
--   45 pull 223.9 34.6 115.7 p30 f16785408 [10489]
--   49 pull 230.1 18.9 115.8 p30 f16785408 [10471,10470]
-- 3. Step 277, leg 2 seq 75-82 (Unstable Corpses 10480: step 275 paused for no sight from the balcony stand, the skip left group 10 alive, six more of group 6 joined, 5 deaths then a wipe). Before:
--   75 move 220.5 8.0 89.5 p0 f0 []
--   76 rest 220.5 8.0 89.5 p0 f1048576 []
--   77 move 220.5 8.0 89.5 p0 f0 []
--   78 pull 240.2 5.1 85.0 p0 f8192 [10480,10481]
--   79 rest 220.5 8.0 89.5 p0 f1048576 []
--   80 pull 248.1 -3.1 85.0 p0 f8192 [10480]
--   81 rest 220.5 8.0 89.5 p0 f1048576 []
--   82 pull 247.3 7.9 85.2 p0 f8192 [10481,10480]
--    After: rest at the balcony F 207.7 2.1 89.0, floor sight stand 231.6 4.85 z 85.2 (the step-off search found sight there), group 10 first, then group 6 in three pairs, each rest F, stand, stand pull, fought back at F.
--   99 pull 242.6 -3.8 85.0 p30 f67117056 [10480]
--   102 pull 248.6 1.5 84.9 p30 f67117056 [10480]
--   105 pull 253.2 -7.2 85.2 p30 f67117056 [10480]
-- 4. Step 335, leg 3 seq 37 (patrol pull of group 3 waited 154 s: 14861 and the Researcher never leave 30 yd of the pack, which stands 8.6 yd from lane 800913740). Before:
--   37 pull 210.9 10.1 115.8 p30 f8192 [10470,10499,10489]
--    After: the patroller 14861 is pulled alone first (it comes into shot at 216.4 2.1), then group 3 with way clearance 8 yd instead of a 30 yd patrol wait.
--   37 pull 216.4 2.1 115.8 p30 f16785408 [14861]
--   38 pull 210.9 10.1 115.8 p8 f8320 [10470,10499,10489]
-- 5. Step 339, leg 3 seq 40 (group 4 pulled with the Researcher, the Risen Guard left alive by the skip of 335, group 3: 8 deaths). Before:
--   38 rest 234.7 22.7 115.9 p0 f1048576 []
--   39 move 234.9 7.3 115.7 p0 f0 []
--   40 pull 220.4 -13.1 115.8 p18 f8320 [10470,10471]
--    After: rest F 251.7 41.3 (41+ yd from the patrol lanes), stand 234.9 7.3, stand pull of the near pair, rest, stand, stand pull of the far pair, both fought back at F.
--   38 pull 210.9 10.1 115.8 p8 f8320 [10470,10499,10489]
--   39 rest 234.7 22.7 115.9 p0 f1048576 []
--   40 rest 251.7 41.3 117.3 p0 f1048576 []
--   41 move 234.9 7.3 115.7 p0 f0 []
--   42 pull 217.9 -8.2 115.8 p18 f67117184 [10470,10471]
--   43 rest 251.7 41.3 117.3 p0 f1048576 []
--   44 move 234.9 7.3 115.7 p0 f0 []
--   45 pull 222.8 -18.1 115.8 p18 f67117184 [10470,10471]
--   46 rest 236.3 8.7 115.8 p0 f1048576 []
-- 6. Step 433, leg 4 seq 41 (the wipe return landed at the step-433 point and the next row walked to 204.0 106.7, 13 yd from the live Necrofiend 20091420). Before:
--   40 move 202.4 124.3 110.1 p0 f0 []
--   41 move 204.0 106.7 106.3 p0 f0 []
--   42 pull 209.2 73.3 104.8 p0 f0 [11551]
--    After: the Necrofiend pair is pulled from the hall stand 200.0 121.5 (the leg 0 seq 97/98 rows, fought back at hall F 205.0 143.0) before the row that walks down.
--   40 move 202.4 124.3 110.1 p0 f0 []
--   41 rest 205.0 143.0 109.8 p0 f1048576 []
--   42 move 200.0 121.5 109.8 p0 f0 []
--   43 pull 201.8 96.0 104.2 p30 f67117056 [11551]
--   44 rest 205.0 143.0 109.8 p0 f1048576 []
--   45 move 204.0 106.7 106.3 p0 f0 []
--   46 pull 209.2 73.3 104.8 p0 f0 [11551]
-- 7. Step 443, leg 4 seq 51 (group 27, six units 10485/10495/10481 on one walk pull, 2 wipes). Before:
--   50 pull 233.0 140.8 95.9 p0 f0 [10495,10485,10481]
--   51 pull 237.3 123.6 95.9 p0 f0 [10485,10495,10481]
--    After: stand 233.0 140.8 (the cleared group 26 point), fought back at F 243.4 148.9, group 27 in two stand pulls of three (north, then south).
--   57 pull 236.7 121.9 95.9 p30 f67117056 [10485,10495,10481]
--   60 pull 233.7 115.3 95.9 p30 f67117056 [10485,10495,10481]
-- 8. Step 446, leg 4 seq 54 (group 30, six units, on top of groups 29 and 31: 8 deaths, 3 wipes). Before:
--   53 pull 234.5 93.8 95.9 p0 f0 [10481,10495,10485]
--   54 pull 250.0 95.7 95.8 p0 f0 [10481,10485,10495]
--   55 pull 254.2 119.0 95.8 p0 f0 [10481,10485,10495]
--    After: stand at the cleared group 29 point 234.5 93.8 (16-18 yd from group 30, 32 yd from group 31); the south pair first, then the four in the north, each a stand pull fought back at the stand.
--   65 pull 250.8 91.0 95.9 p30 f67117056 [10481,10495]
--   68 pull 249.9 97.3 95.9 p30 f67117056 [10481,10485]
-- Counts after this file: 726 steps, 145 pull groups, 405 unit rows (681 / 133 / 388 before).
START TRANSACTION;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` >= 8;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` >= 8;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'scholomance' AND `leg` = 3 AND `seq` >= 37;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 3 AND `seq` >= 37;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` >= 41;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` >= 41;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`) VALUES
('scholomance', 2, 8, 'rest', 0, 149.333, 42.667, 102.073, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before the Students (full run 3 step 224: three Students 20048951/952/956 and a fourth from the north cluster aggroed together, wipe); F is the row right before the stand'),
('scholomance', 2, 9, 'move', 0, 141.067, 51.733, 102.873, 0.000, 0, 0, 0, 0, '', 'Students stand (the old seq 7 node, 13.5-17 yd from the trio at 139-144 65-69; the north Students at 124-136 80-87 are 30+ yd off)'),
('scholomance', 2, 10, 'pull', 0, 143.671, 66.644, 103.350, 5.000, 0, 30, 67117056, 0, '10475', 'pull Students 18a: 20048951 + 20048952 (3.2 yd apart) first, two at a time; stand pull from the stand above, fought back at F 149.3 42.7, 25 yd from the north Students (scout 224: four together killed all five)'),
('scholomance', 2, 11, 'rest', 0, 149.333, 42.667, 102.073, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before the third Student'),
('scholomance', 2, 12, 'move', 0, 141.067, 51.733, 102.873, 0.000, 0, 0, 0, 0, '', 'Students stand (same as the stand above)'),
('scholomance', 2, 13, 'pull', 0, 139.847, 68.564, 103.207, 5.000, 0, 30, 67117056, 0, '10475', 'pull Student 20048956 (18b) alone: 4.4-4.8 yd from 18a (dead); stand pull, fought back at F 149.3 42.7'),
('scholomance', 2, 14, 'move', 0, 140.000, 54.400, 104.206, 0.000, 0, 0, 0, 0, '', 'path'),
('scholomance', 2, 15, 'move', 0, 138.667, 57.867, 102.873, 0.000, 0, 0, 0, 0, '', 'path'),
('scholomance', 2, 16, 'move', 0, 138.667, 60.267, 102.873, 0.000, 0, 0, 0, 0, '', 'path'),
('scholomance', 2, 17, 'move', 0, 140.000, 61.867, 102.873, 0.000, 0, 0, 0, 0, '', 'path'),
('scholomance', 2, 18, 'move', 0, 157.333, 71.467, 102.873, 0.000, 0, 0, 0, 0, '', 'path'),
('scholomance', 2, 19, 'pull', 0, 182.500, 77.890, 104.780, 8.700, 0, 0, 0, 0, '10485,10481,10495', 'pull group 10'),
('scholomance', 2, 20, 'pull', 0, 202.220, 76.480, 104.450, 13.100, 0, 0, 0, 0, '10495,10485,10481', 'pull group 11'),
('scholomance', 2, 21, 'pull', 0, 217.930, 79.940, 104.770, 12.500, 0, 0, 0, 0, '10485,10481,10495', 'pull group 12'),
('scholomance', 2, 22, 'pull', 0, 200.730, 97.840, 104.590, 6.100, 0, 0, 0, 0, '10495,10481,10485', 'pull group 15'),
('scholomance', 2, 23, 'pull', 0, 187.090, 92.540, 104.770, 5.000, 0, 0, 0, 0, '10485', 'pull group 16'),
('scholomance', 2, 24, 'pull', 0, 181.720, 98.060, 104.800, 5.500, 0, 0, 0, 0, '10485,10495', 'pull group 17'),
('scholomance', 2, 25, 'move', 0, 174.667, 78.133, 104.739, 0.000, 0, 0, 0, 0, '', 'path'),
('scholomance', 2, 26, 'move', 0, 192.000, 85.333, 104.473, 0.000, 0, 0, 0, 0, '', 'path'),
('scholomance', 2, 27, 'move', 0, 202.400, 126.667, 109.806, 0.000, 0, 0, 0, 0, '', 'path'),
('scholomance', 2, 28, 'move', 0, 203.467, 128.000, 109.806, 0.000, 0, 0, 0, 0, '', 'path'),
('scholomance', 2, 29, 'move', 0, 229.867, 138.133, 109.806, 0.000, 0, 0, 0, 0, '', 'path'),
('scholomance', 2, 30, 'move', 0, 239.467, 140.533, 109.806, 0.000, 0, 0, 0, 0, '', 'path'),
('scholomance', 2, 31, 'move', 0, 240.267, 140.533, 109.806, 0.000, 0, 0, 0, 0, '', 'path'),
('scholomance', 2, 32, 'move', 0, 256.000, 140.267, 109.806, 0.000, 0, 0, 0, 0, '', 'path'),
('scholomance', 2, 33, 'move', 0, 258.133, 138.933, 110.073, 0.000, 0, 0, 0, 0, '', 'path'),
('scholomance', 2, 34, 'move', 0, 258.866, 88.939, 110.073, 0.000, 0, 0, 0, 0, '', 'path'),
('scholomance', 2, 35, 'move', 0, 259.200, 66.133, 110.073, 0.000, 0, 0, 0, 0, '', 'path'),
('scholomance', 2, 36, 'move', 0, 259.200, 64.000, 110.073, 0.000, 0, 0, 0, 0, '', 'path'),
('scholomance', 2, 37, 'rest', 0, 259.200, 64.000, 110.073, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before the first halls packs (full run 3 step 246: the walk back met group 4, groups 8+9, the Risen Guard walker, the Acolyte walker and group 10 alive after the respawn)'),
('scholomance', 2, 38, 'move', 0, 254.933, 45.600, 117.273, 0.000, 0, 0, 0, 0, '', 'first halls: group 4 stand (14-15 yd from the pack at 239-242 45-54; the walk-in node of the old seq 32)'),
('scholomance', 2, 39, 'pull', 0, 240.669, 49.871, 115.791, 6.000, 0, 30, 67117056, 0, '10471,10470,10499', 'first halls: pull group 4 (leg 0 seq 10 pack: 10471, 10499, 10470, 10471; dead = skipped); stand pull, fought back at 259.2 64.0, no walk into the hall'),
('scholomance', 2, 40, 'rest', 0, 254.933, 45.600, 117.273, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before groups 8 + 9'),
('scholomance', 2, 41, 'move', 0, 251.733, 41.333, 117.273, 0.000, 0, 0, 0, 0, '', 'first halls: groups 8 + 9 stand (16.9 yd from the trio at 239-243 25-32; the old seq 33 node)'),
('scholomance', 2, 42, 'pull', 0, 240.164, 28.856, 115.778, 5.000, 0, 30, 16785408, 0, '10471,10470', 'first halls: pull groups 8 + 9 (leg 0 seq 13 pack, with the Acolyte walker 20300839 on lane 803008390; dead = skipped); stand pull, no walk'),
('scholomance', 2, 43, 'rest', 0, 251.733, 41.333, 117.273, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before the Risen Guard walker'),
('scholomance', 2, 44, 'move', 0, 231.200, 43.200, 115.756, 0.000, 0, 0, 0, 0, '', 'first halls: Risen Guard walker stand = the leg 0 seq 15 stand (the group 10 stand, lane 800488460 passes 11.2 yd off)'),
('scholomance', 2, 45, 'pull', 0, 223.939, 34.625, 115.712, 5.000, 0, 30, 16785408, 0, '10489', 'first halls: pull the Risen Guard walker 20048846 alone (leg 0 seq 16; dead = skipped); stand pull, no walk'),
('scholomance', 2, 46, 'wait_clear', 0, 231.200, 43.200, 115.756, 5.000, 0, 0, 0, 0, '', 'wait for the Risen Guard walker 20048846 (163 yd lap, up to 300 s); skipped when it is dead'),
('scholomance', 2, 47, 'rest', 0, 231.200, 43.200, 115.756, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before group 10'),
('scholomance', 2, 48, 'move', 0, 231.200, 43.200, 115.756, 0.000, 0, 0, 0, 0, '', 'first halls: group 10 stand (23.3-25.4 yd in shot, the leg 0 seq 19 stand)'),
('scholomance', 2, 49, 'pull', 0, 230.142, 18.866, 115.809, 3.000, 0, 30, 16785408, 0, '10471,10470', 'first halls: pull group 10 (20048841, 20048848; leg 0 seq 20; dead = skipped); stand pull, no walk'),
('scholomance', 2, 50, 'rest', 0, 231.200, 43.200, 115.756, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before the walk to the Polkelt stand'),
('scholomance', 2, 51, 'move', 0, 254.933, 45.600, 117.273, 0.000, 0, 0, 0, 0, '', 'path'),
('scholomance', 2, 52, 'move', 0, 251.733, 41.333, 117.273, 0.000, 0, 0, 0, 0, '', 'path'),
('scholomance', 2, 53, 'move', 0, 241.600, 31.733, 115.939, 0.000, 0, 0, 0, 0, '', 'path'),
('scholomance', 2, 54, 'move', 0, 234.667, 22.667, 115.939, 0.000, 0, 0, 0, 0, '', 'path'),
('scholomance', 2, 55, 'move', 0, 234.400, 21.333, 116.739, 0.000, 0, 0, 0, 0, '', 'path'),
('scholomance', 2, 56, 'move', 0, 234.400, 21.333, 116.739, 0.000, 0, 0, 0, 0, '', 'to'),
('scholomance', 2, 57, 'pull', 0, 231.410, -0.610, 115.790, 5.000, 0, 0, 8192, 0, '10471,10470', 'pull group 0'),
('scholomance', 2, 58, 'move', 0, 241.067, 30.933, 115.939, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 2, 59, 'move', 0, 241.600, 31.733, 115.939, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 2, 60, 'move', 0, 251.733, 41.333, 117.273, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 2, 61, 'move', 0, 254.933, 45.600, 117.273, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 2, 62, 'move', 0, 255.467, 60.800, 110.073, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 2, 63, 'move', 0, 256.000, 62.400, 111.139, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 2, 64, 'move', 0, 257.867, 62.933, 111.139, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 2, 65, 'move', 0, 259.200, 64.000, 110.073, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 2, 66, 'move', 0, 259.200, 66.133, 110.073, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 2, 67, 'move', 0, 258.467, 116.128, 110.073, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 2, 68, 'move', 0, 258.133, 138.933, 110.073, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 2, 69, 'move', 0, 256.000, 140.267, 109.806, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 2, 70, 'move', 0, 240.267, 140.533, 109.806, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 2, 71, 'move', 0, 239.467, 140.533, 109.806, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 2, 72, 'move', 0, 229.867, 138.133, 109.806, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 2, 73, 'move', 0, 203.467, 128.000, 109.806, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 2, 74, 'move', 0, 202.400, 126.667, 109.806, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 2, 75, 'move', 0, 192.000, 85.333, 104.473, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 2, 76, 'move', 0, 174.667, 78.133, 104.739, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 2, 77, 'move', 0, 157.333, 71.467, 102.873, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 2, 78, 'move', 0, 140.000, 61.867, 102.873, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 2, 79, 'move', 0, 138.667, 60.267, 102.873, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 2, 80, 'move', 0, 138.667, 57.867, 102.873, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 2, 81, 'move', 0, 140.000, 54.400, 104.206, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 2, 82, 'move', 0, 141.067, 51.733, 102.873, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 2, 83, 'move', 0, 174.133, 36.533, 89.006, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 2, 84, 'move', 0, 182.667, 27.200, 89.006, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 2, 85, 'move', 0, 200.533, 20.533, 89.273, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 2, 86, 'move', 0, 201.067, 20.000, 90.073, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 2, 87, 'move', 0, 206.400, 3.467, 89.006, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 2, 88, 'move', 0, 207.733, 2.133, 89.006, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 2, 89, 'rest', 0, 207.733, 2.133, 89.006, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'),
('scholomance', 2, 90, 'move', 0, 207.733, 2.133, 89.006, 0.000, 0, 0, 0, 0, '', 'pull stand'),
('scholomance', 2, 91, 'pull', 0, 232.000, 5.010, 85.050, 6.400, 0, 0, 8192, 0, '10480', 'pull group 11; stand pull from 207.733 2.133 89.006 (scholo-sw3 step 240: the walk to Polkelt crossed this room)'),
('scholomance', 2, 92, 'rest', 0, 207.733, 2.133, 89.006, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'),
('scholomance', 2, 93, 'pull', 0, 234.260, -10.430, 85.210, 6.900, 0, 0, 8192, 0, '10480,10481', 'pull group 5; stand pull from 207.733 2.133 89.006 (scholo-sw3 step 240: the walk to Polkelt crossed this room)'),
('scholomance', 2, 94, 'rest', 0, 207.733, 2.133, 89.006, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before group 10 (scout 277: the pull went out on a party that had not rested)'),
('scholomance', 2, 95, 'move', 0, 231.600, 4.850, 85.230, 0.000, 0, 0, 0, 0, '', 'Polkelt room sight stand on the floor (scout 275: the balcony stand 207.7 2.1 89.0 has no line of sight to the pack 20 yd away on the floor z 85; the step-off search found sight at 231.6 0.4 / 231.6 4.9 z 85.2)'),
('scholomance', 2, 96, 'pull', 0, 240.190, 5.080, 85.050, 6.600, 0, 30, 67117056, 0, '10480,10481', 'pull group 10 first, from the floor sight stand 231.6 4.9 z 85.2, stand pull, fought back at F 207.7 2.1 89.0 (scout 277: the pause at 275 was skipped, group 10 stayed alive and joined group 6: ten Unstable Corpses, wipe)'),
('scholomance', 2, 97, 'rest', 0, 207.733, 2.133, 89.006, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before group 6a'),
('scholomance', 2, 98, 'move', 0, 231.600, 4.850, 85.230, 0.000, 0, 0, 0, 0, '', 'Polkelt room sight stand (same as above)'),
('scholomance', 2, 99, 'pull', 0, 242.600, -3.750, 84.950, 3.500, 0, 30, 67117056, 0, '10480', 'pull group 6a: two Unstable Corpses at a time (scout 277: six at once, the tank died at 32%); stand pull from the floor stand, fought back at F 207.7 2.1 89.0'),
('scholomance', 2, 100, 'rest', 0, 207.733, 2.133, 89.006, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before group 6b'),
('scholomance', 2, 101, 'move', 0, 231.600, 4.850, 85.230, 0.000, 0, 0, 0, 0, '', 'Polkelt room sight stand (same as above)'),
('scholomance', 2, 102, 'pull', 0, 248.550, 1.500, 84.900, 4.500, 0, 30, 67117056, 0, '10480', 'pull group 6b: two Unstable Corpses at a time (scout 277: six at once, the tank died at 32%); stand pull from the floor stand, fought back at F 207.7 2.1 89.0'),
('scholomance', 2, 103, 'rest', 0, 207.733, 2.133, 89.006, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before group 6c'),
('scholomance', 2, 104, 'move', 0, 231.600, 4.850, 85.230, 0.000, 0, 0, 0, 0, '', 'Polkelt room sight stand (same as above)'),
('scholomance', 2, 105, 'pull', 0, 253.150, -7.200, 85.200, 5.500, 0, 30, 67117056, 0, '10480', 'pull group 6c: two Unstable Corpses at a time (scout 277: six at once, the tank died at 32%); stand pull from the floor stand, fought back at F 207.7 2.1 89.0'),
('scholomance', 2, 106, 'rest', 0, 220.533, 8.000, 89.539, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before the near pair of group 9'),
('scholomance', 2, 107, 'move', 0, 220.533, 8.000, 89.539, 0.000, 0, 0, 0, 0, '', 'pull stand of the group 9 near pair (the old seq 77 stand)'),
('scholomance', 2, 108, 'pull', 0, 247.334, 7.892, 85.219, 5.000, 0, 0, 8192, 0, '10481,10480', 'pull group 9, the near pair (23.1 and 30.5 yd); stand pull from 220.533 8.000 89.539; the four east of them follow from the 245.160 5.320 stand (Unstable Corpses explode: four at once killed the tank at step 287, full run 1b)'),
('scholomance', 2, 109, 'move', 0, 245.160, 5.320, 86.340, 0.000, 0, 0, 0, 0, '', 'path to the pull stand'),
('scholomance', 2, 110, 'rest', 0, 245.160, 5.320, 86.340, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'),
('scholomance', 2, 111, 'move', 0, 245.160, 5.320, 86.340, 0.000, 0, 0, 0, 0, '', 'pull stand'),
('scholomance', 2, 112, 'pull', 0, 257.985, 5.266, 85.021, 6.400, 0, 0, 8192, 0, '10480', 'pull group 9, the far four; stand pull from 245.160 5.320 86.340 (the group 7 and 8 stand), after the near pair is dead (Unstable Corpses explode: four at once killed the tank at step 287, full run 1b)'),
('scholomance', 2, 113, 'rest', 0, 245.160, 5.320, 86.340, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'),
('scholomance', 2, 114, 'pull', 0, 265.160, -3.810, 85.100, 8.300, 0, 0, 8192, 0, '10480,10481', 'pull group 7; stand pull from 245.160 5.320 86.340 (scholo-sw3 step 240: the walk to Polkelt crossed this room)'),
('scholomance', 2, 115, 'rest', 0, 245.160, 5.320, 86.340, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'),
('scholomance', 2, 116, 'pull', 0, 267.650, 8.460, 85.310, 5.000, 0, 0, 8192, 0, '10481', 'pull group 8; stand pull from 245.160 5.320 86.340 (scholo-sw3 step 240: the walk to Polkelt crossed this room)'),
('scholomance', 2, 117, 'move', 0, 220.533, 8.000, 89.539, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 2, 118, 'move', 0, 223.200, 8.267, 87.139, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 2, 119, 'move', 0, 245.160, 5.320, 86.340, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 2, 120, 'boss', 10901, 274.877, 1.334, 85.312, 0.000, 0, 0, 262144, 0, '', 'boss');
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) VALUES
('scholomance', 2, 10, 0, 10475, 143.114, 65.100, 103.226, 'pack', ''),
('scholomance', 2, 10, 1, 10475, 144.228, 68.188, 103.473, 'pack', ''),
('scholomance', 2, 13, 0, 10475, 139.847, 68.564, 103.207, 'pack', ''),
('scholomance', 2, 39, 0, 10471, 240.778, 45.354, 115.791, 'pack', ''),
('scholomance', 2, 39, 1, 10499, 241.602, 48.399, 115.791, 'pack', ''),
('scholomance', 2, 39, 2, 10470, 241.015, 52.071, 115.791, 'pack', ''),
('scholomance', 2, 39, 3, 10471, 239.281, 53.659, 115.791, 'pack', ''),
('scholomance', 2, 42, 0, 10471, 238.317, 30.183, 115.717, 'pack', ''),
('scholomance', 2, 42, 1, 10470, 240.293, 27.834, 115.800, 'pack', ''),
('scholomance', 2, 42, 2, 10470, 242.780, 32.143, 115.791, 'pack', ''),
('scholomance', 2, 42, 3, 10471, 239.267, 25.264, 115.805, 'pack', ''),
('scholomance', 2, 45, 0, 10489, 187.713, 34.222, 115.708, 'pack', ''),
('scholomance', 2, 49, 0, 10471, 230.720, 19.919, 115.809, 'pack', ''),
('scholomance', 2, 49, 1, 10470, 229.563, 17.813, 115.808, 'pack', ''),
('scholomance', 2, 57, 0, 10471, 230.383, -1.700, 115.791, 'pack', ''),
('scholomance', 2, 57, 1, 10470, 232.433, 0.477, 115.791, 'pack', ''),
('scholomance', 2, 91, 0, 10480, 228.171, 9.475, 85.312, 'pack', ''),
('scholomance', 2, 91, 1, 10480, 234.723, 5.203, 84.924, 'pack', ''),
('scholomance', 2, 91, 2, 10480, 233.106, 0.344, 84.924, 'pack', ''),
('scholomance', 2, 93, 0, 10480, 230.050, -9.946, 85.312, 'pack', ''),
('scholomance', 2, 93, 1, 10481, 233.743, -4.854, 84.924, 'pack', ''),
('scholomance', 2, 93, 2, 10480, 237.612, -10.239, 85.312, 'pack', ''),
('scholomance', 2, 93, 3, 10481, 235.624, -16.692, 85.312, 'pack', ''),
('scholomance', 2, 96, 0, 10480, 238.547, -0.144, 84.924, 'pack', ''),
('scholomance', 2, 96, 1, 10481, 241.345, 4.231, 84.924, 'pack', ''),
('scholomance', 2, 96, 2, 10480, 240.676, 11.152, 85.312, 'pack', ''),
('scholomance', 2, 99, 0, 10480, 240.200, -5.200, 84.900, 'pack', ''),
('scholomance', 2, 99, 1, 10480, 245.000, -2.300, 84.900, 'pack', ''),
('scholomance', 2, 102, 0, 10480, 246.700, 3.500, 84.900, 'pack', ''),
('scholomance', 2, 102, 1, 10480, 250.400, -0.500, 84.900, 'pack', ''),
('scholomance', 2, 105, 0, 10480, 249.700, -6.000, 85.100, 'pack', ''),
('scholomance', 2, 105, 1, 10480, 256.600, -8.400, 85.300, 'pack', ''),
('scholomance', 2, 108, 0, 10481, 251.031, 7.456, 85.125, 'pack', ''),
('scholomance', 2, 108, 1, 10480, 243.638, 8.328, 85.312, 'pack', ''),
('scholomance', 2, 112, 0, 10480, 255.595, 10.376, 85.312, 'pack', ''),
('scholomance', 2, 112, 1, 10480, 257.600, 4.961, 84.924, 'pack', ''),
('scholomance', 2, 112, 2, 10480, 256.289, 0.652, 84.924, 'pack', ''),
('scholomance', 2, 112, 3, 10480, 262.456, 5.077, 84.924, 'pack', ''),
('scholomance', 2, 114, 0, 10480, 267.490, -8.149, 85.228, 'pack', ''),
('scholomance', 2, 114, 1, 10481, 263.733, -4.290, 84.924, 'pack', ''),
('scholomance', 2, 114, 2, 10480, 259.328, -5.060, 84.924, 'pack', ''),
('scholomance', 2, 114, 3, 10480, 270.093, 2.269, 85.312, 'pack', ''),
('scholomance', 2, 116, 0, 10481, 267.646, 8.465, 85.312, 'pack', ''),
('scholomance', 2, 120, 0, 10901, 274.877, 1.334, 85.312, 'pack', '');
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`) VALUES
('scholomance', 3, 37, 'pull', 0, 216.400, 2.100, 115.800, 5.000, 0, 30, 16785408, 0, '14861', 'pull the patroller 14861 (20091374, lane 800913740) alone as it comes into shot (216.4 2.1: 27.6 yd from the stand, 8.6 yd from group 3); stand pull from seq 36, no walk (scout 335: the 30 yd patrol wait ran 154 s)'),
('scholomance', 3, 38, 'pull', 0, 210.870, 10.070, 115.790, 5.000, 0, 8, 8320, 0, '10470,10499,10489', 'pull group 3 after the patroller 14861; stand pull from seq 36, way clearance 8 yd (flag 128): the pack is 8.6 yd from lane 800913740, so a 30 yd patrol wait never clears (scout 335, 154 s pause)'),
('scholomance', 3, 39, 'rest', 0, 234.667, 22.667, 115.939, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before group 4'),
('scholomance', 3, 40, 'rest', 0, 251.733, 41.333, 117.273, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before group 4a; F is the row right before the stand (251.7 41.3 is 41+ yd from the Researcher and the Acolyte lanes)'),
('scholomance', 3, 41, 'move', 0, 234.900, 7.300, 115.700, 0.000, 0, 0, 0, 0, '', 'pull group 4 stand (on the line from the path point 251.7 41.3 to the old stand: 24.6-30.8 yd from group 4, 36.5 from group 1, 32.0 from the Researcher lane)'),
('scholomance', 3, 42, 'pull', 0, 217.950, -8.200, 115.800, 4.000, 0, 18, 67117184, 0, '10470,10471', 'pull group 4a: the near pair 20048842 and its Acolyte, two at a time; stand pull, way clearance 18 yd, fought back at F 251.7 41.3 (scout 339: group 4 with the Researcher, the Risen Guard and group 3 on one pull killed the party)'),
('scholomance', 3, 43, 'rest', 0, 251.733, 41.333, 117.273, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before group 4b'),
('scholomance', 3, 44, 'move', 0, 234.900, 7.300, 115.700, 0.000, 0, 0, 0, 0, '', 'pull group 4 stand (the stand above)'),
('scholomance', 3, 45, 'pull', 0, 222.800, -18.100, 115.800, 4.000, 0, 18, 67117184, 0, '10470,10471', 'pull group 4b: the far pair, two at a time; stand pull, way clearance 18 yd, fought back at F 251.7 41.3 (scout 339: group 4 with the Researcher, the Risen Guard and group 3 on one pull killed the party)'),
('scholomance', 3, 46, 'rest', 0, 236.300, 8.650, 115.791, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before groups 0 and 1'),
('scholomance', 3, 47, 'move', 0, 224.000, -4.000, 115.862, 0.000, 0, 0, 0, 0, '', 'pull groups 0 and 1 stand (groups 3 and 4 and the Risen Guard patroller dead: 17.3 yd or more from the Researcher lane 800913510, 20.1-30.2 yd from group 1, 34.4 yd from group 2)'),
('scholomance', 3, 48, 'pull', 0, 192.670, -7.900, 115.700, 5.000, 0, 30, 8192, 0, '10499', 'pull group 0, the Spectral Researcher 20091351 on lane 800913510: stand pull from seq 42'),
('scholomance', 3, 49, 'pull', 0, 199.480, -7.710, 115.790, 6.800, 0, 30, 8192, 0, '10470,10471', 'pull group 1; stand pull from seq 42'),
('scholomance', 3, 50, 'pull', 0, 196.070, 17.920, 115.060, 5.000, 0, 0, 0, 0, '10499,10471', 'pull group 2'),
('scholomance', 3, 51, 'move', 0, 224.000, -4.000, 115.862, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 52, 'move', 0, 234.667, 22.667, 115.939, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 53, 'move', 0, 241.600, 31.733, 115.939, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 54, 'move', 0, 251.733, 41.333, 117.273, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 55, 'move', 0, 254.933, 45.600, 117.273, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 56, 'move', 0, 255.467, 60.800, 110.073, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 57, 'move', 0, 256.000, 62.400, 111.139, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 58, 'move', 0, 257.867, 62.933, 111.139, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 59, 'move', 0, 259.200, 64.000, 110.073, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 60, 'move', 0, 259.200, 66.133, 110.073, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 61, 'move', 0, 258.467, 116.128, 110.073, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 62, 'move', 0, 258.133, 138.933, 110.073, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 63, 'move', 0, 256.000, 140.267, 109.806, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 64, 'move', 0, 240.267, 140.533, 109.806, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 65, 'move', 0, 239.467, 140.533, 109.806, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 66, 'move', 0, 229.867, 138.133, 109.806, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 67, 'move', 0, 203.467, 128.000, 109.806, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 68, 'move', 0, 202.400, 126.667, 109.806, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 69, 'move', 0, 192.000, 85.333, 104.473, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 70, 'move', 0, 174.667, 78.133, 104.739, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 71, 'move', 0, 157.333, 71.467, 102.873, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 72, 'move', 0, 140.000, 61.867, 102.873, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 73, 'move', 0, 138.667, 60.267, 102.873, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 74, 'move', 0, 138.667, 57.867, 102.873, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 75, 'move', 0, 140.000, 54.400, 104.206, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 76, 'move', 0, 141.067, 51.733, 102.873, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 77, 'move', 0, 174.133, 36.533, 89.006, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 78, 'move', 0, 182.667, 27.200, 89.006, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 79, 'move', 0, 200.533, 20.533, 89.273, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 80, 'move', 0, 201.067, 20.000, 90.073, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 81, 'move', 0, 206.400, 3.467, 89.006, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 82, 'move', 0, 207.733, 2.133, 89.006, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 83, 'move', 0, 223.200, 8.267, 87.139, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 84, 'move', 0, 220.533, 8.000, 89.539, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 85, 'move', 0, 215.467, 2.400, 89.006, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 86, 'move', 0, 213.333, 2.133, 89.006, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 87, 'move', 0, 207.733, 2.133, 89.006, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 88, 'move', 0, 206.400, 3.467, 89.006, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 89, 'move', 0, 201.067, 20.000, 90.073, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 90, 'move', 0, 200.533, 20.533, 89.273, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 91, 'move', 0, 183.467, 20.267, 89.539, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 92, 'move', 0, 182.933, 16.267, 86.873, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 93, 'move', 0, 183.200, 5.067, 78.073, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 94, 'move', 0, 184.267, 4.800, 75.673, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 95, 'move', 0, 200.267, 1.867, 75.673, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 3, 96, 'pull', 0, 231.030, 3.780, 72.670, 6.000, 0, 0, 0, 0, '10491', 'pull group 12'),
('scholomance', 3, 97, 'pull', 0, 244.460, 5.790, 72.670, 5.200, 0, 0, 0, 0, '10491', 'pull group 13'),
('scholomance', 3, 98, 'boss', 10502, 265.956, 0.903, 75.333, 0.000, 0, 0, 262144, 0, '', 'boss');
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) VALUES
('scholomance', 3, 37, 0, 14861, 164.891, -1.127, 115.791, 'pack', ''),
('scholomance', 3, 38, 0, 10470, 209.375, 12.437, 115.791, 'pack', ''),
('scholomance', 3, 38, 1, 10499, 212.651, 9.727, 115.791, 'pack', ''),
('scholomance', 3, 38, 2, 10489, 210.576, 8.043, 115.791, 'pack', ''),
('scholomance', 3, 42, 0, 10470, 217.200, -7.800, 115.800, 'pack', ''),
('scholomance', 3, 42, 1, 10471, 218.700, -8.600, 115.800, 'pack', ''),
('scholomance', 3, 45, 0, 10471, 221.800, -18.500, 115.800, 'pack', ''),
('scholomance', 3, 45, 1, 10470, 223.800, -17.700, 115.800, 'pack', ''),
('scholomance', 3, 48, 0, 10499, 192.673, -7.899, 115.703, 'pack', ''),
('scholomance', 3, 49, 0, 10470, 193.834, -5.095, 115.791, 'pack', ''),
('scholomance', 3, 49, 1, 10471, 195.370, -2.934, 115.791, 'pack', ''),
('scholomance', 3, 49, 2, 10470, 202.461, -9.188, 115.791, 'pack', ''),
('scholomance', 3, 49, 3, 10471, 204.741, -9.727, 115.791, 'pack', ''),
('scholomance', 3, 49, 4, 10470, 200.975, -11.622, 115.791, 'pack', ''),
('scholomance', 3, 50, 0, 10499, 196.108, 16.179, 115.079, 'pack', ''),
('scholomance', 3, 50, 1, 10471, 196.023, 19.662, 115.048, 'pack', ''),
('scholomance', 3, 96, 0, 10491, 226.854, 0.262, 72.673, 'pack', ''),
('scholomance', 3, 96, 1, 10491, 235.207, 7.296, 72.673, 'pack', ''),
('scholomance', 3, 97, 0, 10491, 240.808, 8.765, 72.673, 'pack', ''),
('scholomance', 3, 97, 1, 10491, 248.115, 2.809, 72.668, 'pack', ''),
('scholomance', 3, 98, 0, 10502, 265.956, 0.903, 75.333, 'pack', '');
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`) VALUES
('scholomance', 4, 41, 'rest', 0, 205.000, 143.000, 109.750, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before the Necrofiends (scout 433: the wipe return landed at the step-433 point and the next row walked into the live Necrofiend 20091420 13 yd off)'),
('scholomance', 4, 42, 'move', 0, 200.000, 121.500, 109.800, 0.000, 0, 0, 0, 0, '', 'pull the Necrofiends stand (the leg 0 seq 97 stand: lane 800914200 in shot only at 203.4 94.1, 26.1 yd or more from every live unit)'),
('scholomance', 4, 43, 'pull', 0, 201.770, 96.024, 104.244, 5.000, 0, 30, 67117056, 0, '11551', 'pull the Necrofiend patrollers 20048469 and 20091420 BEFORE the walk down to the Barov rooms (the leg 0 seq 98 pull; dead = skipped); stand pull, fought back at hall F 205.0 143.0'),
('scholomance', 4, 44, 'rest', 0, 205.000, 143.000, 109.750, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before the walk down'),
('scholomance', 4, 45, 'move', 0, 204.000, 106.667, 106.339, 0.000, 0, 0, 0, 0, '', 'approach path'),
('scholomance', 4, 46, 'pull', 0, 209.230, 73.280, 104.800, 5.000, 0, 0, 0, 0, '11551', 'pull group 11'),
('scholomance', 4, 47, 'pull', 0, 277.140, 149.870, 95.910, 5.000, 0, 0, 0, 0, '10481', 'pull group 19'),
('scholomance', 4, 48, 'pull', 0, 273.950, 142.370, 95.890, 8.100, 0, 0, 0, 0, '10495,10485', 'pull group 20'),
('scholomance', 4, 49, 'pull', 0, 254.500, 143.500, 95.860, 7.000, 0, 0, 0, 0, '10481,10495,10485', 'pull group 21'),
('scholomance', 4, 50, 'pull', 0, 264.370, 164.300, 95.910, 5.000, 0, 0, 0, 0, '10495', 'pull group 22'),
('scholomance', 4, 51, 'pull', 0, 268.310, 170.710, 95.820, 5.600, 0, 0, 0, 0, '10481,10495,10485', 'pull group 23'),
('scholomance', 4, 52, 'pull', 0, 246.030, 169.430, 95.910, 5.000, 0, 0, 0, 0, '10485', 'pull group 24'),
('scholomance', 4, 53, 'pull', 0, 243.440, 148.860, 95.860, 6.200, 0, 0, 0, 0, '10485,10495,10481', 'pull group 25'),
('scholomance', 4, 54, 'pull', 0, 233.010, 140.820, 95.910, 7.000, 0, 0, 0, 0, '10495,10485,10481', 'pull group 26'),
('scholomance', 4, 55, 'rest', 0, 243.400, 148.900, 95.900, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before group 27a; F is the cleared group 25 point'),
('scholomance', 4, 56, 'move', 0, 233.000, 140.800, 95.900, 0.000, 0, 0, 0, 0, '', 'group 27 stand (the cleared group 26 point: 15-28 yd from the pack, 30 yd or more from group 31)'),
('scholomance', 4, 57, 'pull', 0, 236.700, 121.900, 95.900, 7.000, 0, 30, 67117056, 0, '10485,10495,10481', 'pull group 27a: the north three (scout 443: all six at once, plus the next pack, two wipes); stand pull, fought back at F 243.4 148.9'),
('scholomance', 4, 58, 'rest', 0, 243.400, 148.900, 95.900, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before group 27b; F is the cleared group 25 point'),
('scholomance', 4, 59, 'move', 0, 233.000, 140.800, 95.900, 0.000, 0, 0, 0, 0, '', 'group 27 stand (the cleared group 26 point: 15-28 yd from the pack, 30 yd or more from group 31)'),
('scholomance', 4, 60, 'pull', 0, 233.700, 115.300, 95.900, 7.500, 0, 30, 67117056, 0, '10485,10495,10481', 'pull group 27b: the south three (scout 443: all six at once, plus the next pack, two wipes); stand pull, fought back at F 243.4 148.9'),
('scholomance', 4, 61, 'pull', 0, 233.830, 115.830, 95.890, 5.600, 0, 0, 0, 0, '10495,10485,10481', 'pull group 28'),
('scholomance', 4, 62, 'pull', 0, 234.480, 93.780, 95.870, 8.500, 0, 0, 0, 0, '10481,10495,10485', 'pull group 29'),
('scholomance', 4, 63, 'rest', 0, 234.500, 93.800, 95.900, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before group 30a (scout 446: the six of group 30 on the group 29 and 31 packs, 3 wipes)'),
('scholomance', 4, 64, 'move', 0, 234.500, 93.800, 95.900, 0.000, 0, 0, 0, 0, '', 'group 30 stand (the cleared group 29 point: 16-18 yd from group 30, 32 yd from group 31)'),
('scholomance', 4, 65, 'pull', 0, 250.800, 91.000, 95.900, 3.500, 0, 30, 67117056, 0, '10481,10495', 'pull group 30a: the south pair, group 29 dead; stand pull, fought back at the stand'),
('scholomance', 4, 66, 'rest', 0, 234.500, 93.800, 95.900, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before group 30b (scout 446: the six of group 30 on the group 29 and 31 packs, 3 wipes)'),
('scholomance', 4, 67, 'move', 0, 234.500, 93.800, 95.900, 0.000, 0, 0, 0, 0, '', 'group 30 stand (the cleared group 29 point: 16-18 yd from group 30, 32 yd from group 31)'),
('scholomance', 4, 68, 'pull', 0, 249.900, 97.300, 95.900, 5.000, 0, 30, 67117056, 0, '10481,10485', 'pull group 30b: the four in the north, group 29 dead; stand pull, fought back at the stand'),
('scholomance', 4, 69, 'pull', 0, 254.240, 119.010, 95.840, 6.000, 0, 0, 0, 0, '10481,10485,10495', 'pull group 31'),
('scholomance', 4, 70, 'pull', 0, 273.690, 121.930, 95.890, 8.200, 0, 0, 0, 0, '10485,10481', 'pull group 32'),
('scholomance', 4, 71, 'pull', 0, 272.370, 114.150, 95.910, 5.000, 0, 0, 0, 0, '10495', 'pull group 33'),
('scholomance', 4, 72, 'pull', 0, 278.480, 102.830, 95.910, 5.000, 0, 0, 0, 0, '10481', 'pull group 34'),
('scholomance', 4, 73, 'pull', 0, 272.100, 94.860, 95.870, 7.600, 0, 0, 0, 0, '10485,10495,10481', 'pull group 35'),
('scholomance', 4, 74, 'boss', 10503, 268.223, 73.633, 95.924, 0.000, 0, 0, 0, 0, '', 'boss');
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) VALUES
('scholomance', 4, 43, 0, 11551, 209.233, 73.282, 104.798, 'pack', ''),
('scholomance', 4, 43, 1, 11551, 210.082, 82.179, 104.244, 'pack', ''),
('scholomance', 4, 46, 0, 11551, 209.233, 73.282, 104.798, 'pack', ''),
('scholomance', 4, 47, 0, 10481, 277.144, 149.866, 95.906, 'pack', ''),
('scholomance', 4, 48, 0, 10495, 269.970, 139.975, 95.906, 'pack', ''),
('scholomance', 4, 48, 1, 10485, 276.612, 137.261, 95.906, 'pack', ''),
('scholomance', 4, 48, 2, 10485, 275.673, 138.079, 95.823, 'pack', ''),
('scholomance', 4, 48, 3, 10485, 269.936, 148.813, 95.906, 'pack', ''),
('scholomance', 4, 49, 0, 10481, 249.908, 142.919, 95.922, 'pack', ''),
('scholomance', 4, 49, 1, 10495, 256.015, 136.885, 95.922, 'pack', ''),
('scholomance', 4, 49, 2, 10485, 259.240, 144.555, 95.906, 'pack', ''),
('scholomance', 4, 49, 3, 10485, 252.943, 149.551, 95.906, 'pack', ''),
('scholomance', 4, 50, 0, 10495, 265.158, 164.331, 95.911, 'pack', ''),
('scholomance', 4, 51, 0, 10481, 265.328, 168.933, 95.823, 'pack', ''),
('scholomance', 4, 51, 1, 10495, 264.715, 172.379, 95.823, 'pack', ''),
('scholomance', 4, 51, 2, 10485, 268.626, 167.697, 95.823, 'pack', ''),
('scholomance', 4, 51, 3, 10485, 271.011, 170.131, 95.823, 'pack', ''),
('scholomance', 4, 51, 4, 10485, 271.869, 174.425, 95.823, 'pack', ''),
('scholomance', 4, 52, 0, 10485, 246.028, 169.426, 95.906, 'pack', ''),
('scholomance', 4, 53, 0, 10485, 237.726, 149.281, 95.906, 'pack', ''),
('scholomance', 4, 53, 1, 10495, 248.675, 148.015, 95.906, 'pack', ''),
('scholomance', 4, 53, 2, 10481, 248.675, 148.015, 95.906, 'pack', ''),
('scholomance', 4, 54, 0, 10495, 231.402, 138.164, 95.906, 'pack', ''),
('scholomance', 4, 54, 1, 10485, 237.709, 137.717, 95.906, 'pack', ''),
('scholomance', 4, 54, 2, 10481, 229.919, 146.578, 95.906, 'pack', ''),
('scholomance', 4, 57, 0, 10485, 234.100, 125.700, 95.900, 'pack', ''),
('scholomance', 4, 57, 1, 10485, 240.500, 121.600, 95.900, 'pack', ''),
('scholomance', 4, 57, 2, 10481, 235.500, 118.400, 95.900, 'pack', ''),
('scholomance', 4, 60, 0, 10485, 229.700, 118.900, 95.900, 'pack', ''),
('scholomance', 4, 60, 1, 10495, 231.800, 112.500, 95.900, 'pack', ''),
('scholomance', 4, 60, 2, 10485, 239.600, 114.400, 95.800, 'pack', ''),
('scholomance', 4, 62, 0, 10481, 233.139, 87.970, 95.906, 'pack', ''),
('scholomance', 4, 62, 1, 10495, 241.468, 89.064, 95.906, 'pack', ''),
('scholomance', 4, 62, 2, 10481, 236.007, 94.437, 95.906, 'pack', ''),
('scholomance', 4, 62, 3, 10485, 239.970, 100.049, 95.906, 'pack', ''),
('scholomance', 4, 62, 4, 10485, 230.980, 96.410, 95.906, 'pack', ''),
('scholomance', 4, 65, 0, 10481, 250.700, 91.500, 95.900, 'pack', ''),
('scholomance', 4, 65, 1, 10495, 250.900, 90.600, 95.900, 'pack', ''),
('scholomance', 4, 68, 0, 10481, 252.300, 96.100, 95.800, 'pack', ''),
('scholomance', 4, 68, 1, 10485, 247.600, 96.700, 95.800, 'pack', ''),
('scholomance', 4, 68, 2, 10485, 249.700, 98.700, 95.900, 'pack', ''),
('scholomance', 4, 68, 3, 10485, 250.100, 97.800, 95.900, 'pack', ''),
('scholomance', 4, 69, 0, 10481, 252.488, 122.250, 95.823, 'pack', ''),
('scholomance', 4, 69, 1, 10485, 255.746, 124.701, 95.922, 'pack', ''),
('scholomance', 4, 69, 2, 10495, 251.924, 121.055, 95.922, 'pack', ''),
('scholomance', 4, 69, 3, 10485, 253.599, 114.743, 95.922, 'pack', ''),
('scholomance', 4, 69, 4, 10485, 253.803, 113.747, 95.906, 'pack', ''),
('scholomance', 4, 70, 0, 10485, 268.777, 119.552, 95.906, 'pack', ''),
('scholomance', 4, 70, 1, 10485, 268.703, 122.129, 95.922, 'pack', ''),
('scholomance', 4, 70, 2, 10485, 272.150, 125.055, 95.906, 'pack', ''),
('scholomance', 4, 70, 3, 10481, 274.728, 120.556, 95.906, 'pack', ''),
('scholomance', 4, 70, 4, 10481, 277.273, 125.316, 95.922, 'pack', ''),
('scholomance', 4, 70, 5, 10485, 280.182, 117.704, 95.906, 'pack', ''),
('scholomance', 4, 71, 0, 10495, 271.622, 113.912, 95.922, 'pack', ''),
('scholomance', 4, 72, 0, 10481, 278.477, 102.834, 95.906, 'pack', ''),
('scholomance', 4, 73, 0, 10485, 267.353, 96.308, 95.906, 'pack', ''),
('scholomance', 4, 73, 1, 10495, 270.265, 102.134, 95.906, 'pack', ''),
('scholomance', 4, 73, 2, 10481, 272.728, 96.877, 95.906, 'pack', ''),
('scholomance', 4, 73, 3, 10485, 271.678, 94.387, 95.823, 'pack', ''),
('scholomance', 4, 73, 4, 10485, 271.305, 90.308, 95.906, 'pack', ''),
('scholomance', 4, 74, 0, 10503, 268.223, 73.633, 95.924, 'pack', '');
COMMIT;
