-- Stratholme (undead side) leg 2 after the stratud-r6a run (level 60, steps 257-310 of the r6 numbering): the group 3 -> group 4
-- corner of the Maleki leg is taken one patrol at a time.
-- step 284 (leg 2 seq 22, the walk to group 4's stand 3972.95 -3591.59 on group 3's spot): 8 member deaths, the tank twice, to
--   the Crypt Beast 10413 (group 4, formation 20053905 with the Wailing Banshee 20054287), group 5's Plague Ghoul and Ghoul Ravener,
--   a Shrieking Banshee and a Rockwing Gargoyle. The lone patroller 10412 20053899 (path 800538990, no formation) walked 9.9 yd from
--   that stand, and the Crypt Beast's lane (800539050) runs 4.5 yd from group 5's Plague Ghoul 20053592.
-- step 287 (group 4's stand pull): the patrol gate waited 610 s on the Shrieking Banshee 20054268 (group 12, formation 20053904,
--   path 800542680) within 30 yd of the pull's way and paused.
-- From group 3's stand 3972 -3567.6: group 12 first (26.4 yd to its 10412, lane 25.7 yd; the formation's static and patroller
--   cannot be split), then 20053899 alone (node 1, 24.5 yd). Then group 4's formation from 3972.95 -3591.59 (lane 24.3 yd), shot
--   only within 3 yd of the Crypt Beast's west node (11.0-12.0 yd from group 5). Each patrol pull is followed by a 180 s wait_clear.
--   Old seq 22-24 become 32-34, old 25 splits into 30 and 35, old 43 (group 12) moves to 25; old 26-42 shift to 37-53, 44-59 to 54-69.
-- Idempotent: DELETE + INSERT of fixed rows of leg 2 seq >= 22; never edit this file once applied; add a newer migration.
-- stratholme_undead: map 329, 6 legs, 409 steps, 100 pull groups, 313 unit rows
START TRANSACTION;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_undead' AND `leg` = 2 AND `seq` >= 22;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_undead' AND `leg` = 2 AND `seq` >= 22;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`) VALUES
('stratholme_undead', 2, 22, 'move', 0, 3972.000, -3567.570, 126.819, 0.000, 0, 0, 0, 0, '', 'path to the pull stand'),
('stratholme_undead', 2, 23, 'rest', 0, 3972.000, -3567.570, 126.819, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'),
('stratholme_undead', 2, 24, 'move', 0, 3972.000, -3567.570, 126.819, 0.000, 0, 0, 0, 0, '', 'pull stand'),
-- stratud-r6a step 287: the group 4 stand pull waited 610 s on this banshee within 30 yd of its way, and paused.
('stratholme_undead', 2, 25, 'pull', 0, 3996.180, -3561.070, 125.510, 6.600, 0, 22, 8192, 0, '10463,10412', 'pull group 12 (formation 20053904: the 10412 and the patrol banshee 20054268, path 800542680) before group 4: stand pull from 3972 -3567.6, 26.4 yd to the 10412, lane 25.7 yd'),
('stratholme_undead', 2, 26, 'wait_clear', 0, 3972.000, -3567.570, 126.819, 8.000, 0, 0, 0, 180, '', 'wait for the patroller 20054268 (path 800542680): holds while its fight is within 8 yd of the stand, up to 180 s'),
('stratholme_undead', 2, 27, 'move', 0, 3972.000, -3567.570, 126.819, 0.000, 0, 0, 0, 0, '', 'path to the pull stand'),
('stratholme_undead', 2, 28, 'rest', 0, 3972.000, -3567.570, 126.819, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'),
('stratholme_undead', 2, 29, 'move', 0, 3972.000, -3567.570, 126.819, 0.000, 0, 0, 0, 0, '', 'pull stand'),
-- stratud-r6a step 284: its lane ran 9.9 yd from group 4's old stand, where the party met group 4 and group 5.
('stratholme_undead', 2, 30, 'pull', 0, 3985.150, -3588.230, 127.607, 8.000, 0, 12, 8192, 0, '10412', 'the lone patroller 10412 20053899 (path 800538990, no formation; out of group 4): stand pull from 3972 -3567.6, centre on its node 1 24.5 yd from the stand'),
('stratholme_undead', 2, 31, 'wait_clear', 0, 3972.000, -3567.570, 126.819, 8.000, 0, 0, 0, 180, '', 'wait for the patroller 20053899 (path 800538990): holds while its fight is within 8 yd of the stand, up to 180 s'),
('stratholme_undead', 2, 32, 'move', 0, 3972.950, -3591.590, 128.776, 0.000, 0, 0, 0, 0, '', 'path to the pull stand'),
('stratholme_undead', 2, 33, 'rest', 0, 3972.950, -3591.590, 128.776, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'),
('stratholme_undead', 2, 34, 'move', 0, 3972.950, -3591.590, 128.776, 0.000, 0, 0, 0, 0, '', 'pull stand'),
-- stratud-r6a step 284: 8 deaths, the Crypt Beast's lane runs 4.5 yd from group 5's Plague Ghoul.
('stratholme_undead', 2, 35, 'pull', 0, 3997.040, -3588.570, 128.426, 3.000, 0, 22, 8192, 0, '10413,10464', 'pull group 4 (formation 20053905: the Crypt Beast 10413 and the Wailing Banshee 10464 20054287): stand pull from 3972.95 -3591.59, 24.3 yd, shot only within 3 yd of the Crypt Beast''s west node, 11.0-12.0 yd from group 5'),
('stratholme_undead', 2, 36, 'wait_clear', 0, 3972.950, -3591.590, 128.776, 8.000, 0, 0, 0, 180, '', 'wait for the patrollers 20053905 and 20054287 (paths 800539050, 800542870): holds while their fight is within 8 yd of the stand, up to 180 s'),
('stratholme_undead', 2, 37, 'pull', 0, 4008.570, -3594.090, 130.410, 5.000, 0, 0, 0, 0, '10405,10406', 'pull group 5'),
('stratholme_undead', 2, 38, 'move', 0, 3993.200, -3602.720, 128.873, 0.000, 0, 0, 0, 0, '', 'path to the pull stand'),
('stratholme_undead', 2, 39, 'rest', 0, 3993.200, -3602.720, 128.873, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'),
('stratholme_undead', 2, 40, 'move', 0, 3993.200, -3602.720, 128.873, 0.000, 0, 0, 0, 0, '', 'pull stand'),
('stratholme_undead', 2, 41, 'pull', 0, 3999.670, -3617.450, 129.101, 8.000, 0, 12, 8192, 0, '10463', 'pull group 8, the patrol banshee 20054252 (path 800542520): stand pull before groups 6 and 7, centre on its loop node 3, 16.1 yd from the stand (stratud-r4b: its lane 10.9-23.1 yd from group 4''s banshee lane; a 10463 joined the group 6 wipe at step 283)'),
('stratholme_undead', 2, 42, 'wait_clear', 0, 3993.200, -3602.720, 128.873, 8.000, 0, 0, 0, 120, '', 'wait for the patroller 20054252 (path 800542520): holds while its fight is within 8 yd of the stand, up to 120 s (the stand pull before it waits for the patroller to come into shot)'),
('stratholme_undead', 2, 43, 'move', 0, 3998.290, -3605.020, 129.409, 0.000, 0, 0, 0, 0, '', 'path to the pull stand'),
('stratholme_undead', 2, 44, 'rest', 0, 3998.290, -3605.020, 129.409, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'),
('stratholme_undead', 2, 45, 'move', 0, 3998.290, -3605.020, 129.409, 0.000, 0, 0, 0, 0, '', 'pull stand'),
('stratholme_undead', 2, 46, 'pull', 0, 4022.600, -3617.640, 131.350, 5.000, 0, 0, 8192, 0, '10400,10398', 'pull group 6: stand pull from 3998.3 -3605.0 (23.6-31.5 yd; stratud-r4b step 283: the plain pull''s walk drew group 7 and a banshee, 3 necromancers and 3 shadowcasters, 8 deaths and a wipe)'),
('stratholme_undead', 2, 47, 'pull', 0, 4001.600, -3640.670, 131.840, 5.000, 0, 0, 0, 0, '10400,10398', 'pull group 7'),
('stratholme_undead', 2, 48, 'pull', 0, 3980.430, -3623.110, 130.010, 9.600, 0, 0, 0, 0, '10412,10407,10405', 'pull group 9'),
('stratholme_undead', 2, 49, 'pull', 0, 3974.180, -3645.930, 133.510, 6.200, 0, 0, 0, 0, '10463,10406,10405', 'pull group 10'),
('stratholme_undead', 2, 50, 'pull', 0, 3949.780, -3641.360, 135.650, 8.200, 0, 0, 0, 0, '10408,10406,10407', 'pull group 11'),
('stratholme_undead', 2, 51, 'move', 0, 3956.985, -3639.572, 133.652, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_undead', 2, 52, 'move', 0, 3978.400, -3623.000, 130.112, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_undead', 2, 53, 'move', 0, 3984.255, -3613.055, 129.351, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_undead', 2, 54, 'pull', 0, 3988.890, -3541.870, 124.690, 5.000, 0, 0, 0, 0, '10400', 'pull group 13'),
('stratholme_undead', 2, 55, 'pull', 0, 4014.250, -3540.640, 122.870, 5.000, 0, 0, 0, 0, '10464', 'pull group 14'),
('stratholme_undead', 2, 56, 'pull', 0, 4022.350, -3558.360, 126.130, 5.000, 0, 0, 0, 0, '10406,10405', 'pull group 15'),
('stratholme_undead', 2, 57, 'pull', 0, 4017.730, -3520.390, 122.100, 7.700, 0, 0, 0, 0, '10405,10407', 'pull group 16'),
('stratholme_undead', 2, 58, 'pull', 0, 4048.210, -3520.040, 121.660, 5.000, 0, 0, 0, 0, '10408', 'pull group 17'),
('stratholme_undead', 2, 59, 'pull', 0, 4056.420, -3516.300, 122.230, 5.000, 0, 0, 0, 0, '10405,10406', 'pull group 18'),
('stratholme_undead', 2, 60, 'move', 0, 4047.666, -3534.933, 124.275, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_undead', 2, 61, 'move', 0, 4041.267, -3535.733, 123.895, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_undead', 2, 62, 'move', 0, 4029.000, -3544.267, 124.127, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_undead', 2, 63, 'move', 0, 4008.733, -3573.867, 128.631, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_undead', 2, 64, 'move', 0, 4006.066, -3584.000, 129.563, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_undead', 2, 65, 'move', 0, 4012.695, -3610.215, 130.886, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_undead', 2, 66, 'move', 0, 4034.121, -3645.879, 135.674, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_undead', 2, 67, 'boss', 10438, 4035.810, -3647.780, 135.738, 0.000, 0, 0, 262144, 0, '10398,10400', 'boss'),
('stratholme_undead', 2, 68, 'wait_object', 175381, 4038.130, -3649.910, 135.658, 40.000, 0, 1, 0, 120, '', 'Wait for the scripted door to open'),
('stratholme_undead', 2, 69, 'pull', 0, 4059.170, -3668.050, 133.340, 8.900, 0, 0, 0, 0, '10399', 'pull group 21');
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) VALUES
('stratholme_undead', 2, 25, 0, 10463, 3997.020, -3566.960, 126.309, 'patrol', ''),
('stratholme_undead', 2, 25, 1, 10412, 3995.330, -3555.180, 124.711, 'pack', ''),
('stratholme_undead', 2, 30, 0, 10412, 3985.150, -3588.230, 127.607, 'patrol', ''),
('stratholme_undead', 2, 35, 0, 10413, 3997.040, -3588.570, 128.426, 'patrol', ''),
('stratholme_undead', 2, 35, 1, 10464, 3993.200, -3602.720, 128.873, 'patrol', ''),
('stratholme_undead', 2, 37, 0, 10405, 4006.360, -3596.170, 130.203, 'pack', ''),
('stratholme_undead', 2, 37, 1, 10406, 4011.420, -3596.380, 130.905, 'pack', ''),
('stratholme_undead', 2, 37, 2, 10406, 4007.920, -3589.730, 130.129, 'pack', ''),
('stratholme_undead', 2, 41, 0, 10463, 4001.460, -3630.330, 130.046, 'patrol', ''),
('stratholme_undead', 2, 46, 0, 10400, 4023.590, -3616.790, 131.632, 'pack', ''),
('stratholme_undead', 2, 46, 1, 10398, 4021.410, -3618.520, 131.038, 'pack', ''),
('stratholme_undead', 2, 46, 2, 10400, 4019.960, -3614.270, 131.606, 'pack', ''),
('stratholme_undead', 2, 46, 3, 10398, 4025.440, -3620.960, 131.121, 'pack', ''),
('stratholme_undead', 2, 47, 0, 10398, 3999.920, -3639.640, 131.909, 'pack', ''),
('stratholme_undead', 2, 47, 1, 10398, 4000.770, -3642.530, 131.913, 'pack', ''),
('stratholme_undead', 2, 47, 2, 10400, 4004.100, -3639.830, 131.702, 'pack', ''),
('stratholme_undead', 2, 48, 0, 10407, 3979.070, -3620.750, 129.757, 'pack', ''),
('stratholme_undead', 2, 48, 1, 10405, 3973.070, -3623.110, 130.109, 'pack', ''),
('stratholme_undead', 2, 48, 2, 10412, 3989.160, -3625.460, 130.152, 'pack', ''),
('stratholme_undead', 2, 49, 0, 10406, 3975.150, -3648.300, 133.832, 'pack', ''),
('stratholme_undead', 2, 49, 1, 10405, 3972.590, -3649.000, 134.522, 'pack', ''),
('stratholme_undead', 2, 49, 2, 10463, 3974.810, -3640.500, 132.177, 'pack', ''),
('stratholme_undead', 2, 50, 0, 10407, 3949.970, -3636.000, 134.591, 'pack', ''),
('stratholme_undead', 2, 50, 1, 10406, 3951.680, -3648.490, 136.914, 'pack', ''),
('stratholme_undead', 2, 50, 2, 10407, 3942.940, -3638.150, 136.920, 'pack', ''),
('stratholme_undead', 2, 54, 0, 10400, 3988.430, -3540.570, 124.662, 'pack', ''),
('stratholme_undead', 2, 54, 1, 10400, 3992.310, -3541.650, 124.509, 'pack', ''),
('stratholme_undead', 2, 55, 0, 10464, 4014.250, -3540.640, 122.870, 'pack', ''),
('stratholme_undead', 2, 56, 0, 10406, 4020.850, -3556.550, 125.597, 'pack', ''),
('stratholme_undead', 2, 56, 1, 10405, 4019.970, -3561.340, 126.630, 'pack', ''),
('stratholme_undead', 2, 56, 2, 10406, 4026.230, -3557.180, 126.157, 'pack', ''),
('stratholme_undead', 2, 57, 0, 10407, 4019.100, -3522.990, 122.102, 'pack', ''),
('stratholme_undead', 2, 57, 1, 10405, 4016.600, -3516.250, 122.130, 'pack', ''),
('stratholme_undead', 2, 57, 2, 10405, 4022.910, -3517.330, 122.107, 'pack', ''),
('stratholme_undead', 2, 57, 3, 10405, 4012.300, -3524.990, 122.062, 'pack', ''),
('stratholme_undead', 2, 58, 0, 10408, 4048.210, -3520.040, 121.658, 'patrol', ''),
('stratholme_undead', 2, 59, 0, 10406, 4058.270, -3517.760, 122.389, 'pack', ''),
('stratholme_undead', 2, 59, 1, 10405, 4054.570, -3514.830, 122.070, 'pack', ''),
('stratholme_undead', 2, 67, 0, 10438, 4035.810, -3647.780, 135.738, 'boss', ''),
('stratholme_undead', 2, 67, 1, 10398, 4029.560, -3639.270, 133.738, 'first', ''),
('stratholme_undead', 2, 67, 2, 10400, 4027.780, -3641.100, 133.629, 'first', ''),
('stratholme_undead', 2, 69, 0, 10399, 4057.550, -3666.560, 135.737, 'pack', ''),
('stratholme_undead', 2, 69, 1, 10399, 4065.720, -3665.170, 132.738, 'pack', ''),
('stratholme_undead', 2, 69, 2, 10399, 4057.060, -3674.900, 132.738, 'pack', ''),
('stratholme_undead', 2, 69, 3, 10399, 4063.170, -3660.810, 132.738, 'pack', ''),
('stratholme_undead', 2, 69, 4, 10399, 4052.360, -3672.820, 132.738, 'pack', '');
COMMIT;
