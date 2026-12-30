-- The Alcaz Prison plan (alcaz_prison) leg 0: core 0.1.43 restores Tidemistress Ca'zass (entry 255997, spawn
-- guid 48186004 at -8797.0 2965.6 18.7, map 2994; classic_boss_alcaz_cazass), but the plan had no boss step or
-- ai_dungeon_boss row for her, so a full run ended with her alive.
--
-- Route distances to her spawn (3D): leg 0 seq 10 move (-8789.3 2972.3 17.6) is 10.27 yd; leg 0 seq 8 move
-- (-8803.5 2974.1 17.6) is 10.76 yd; leg 0 seq 12 move (-8791.2 2955.7 17.6) is 11.53 yd. The boss step is
-- inserted right after leg 0 seq 10, the nearest route point, and old leg 0 seq 11-23 shift to seq 12-24.
--
-- Idempotent: deletes leg 0 seq >= 11 (units first) and writes the same rows; the ai_dungeon_boss upsert keeps a
-- non-empty existing name. Never edit this file once applied; add a newer migration.
--
-- alcaz_prison: map 2994, 4 legs, 77 steps, 33 pull groups, 81 unit rows

START TRANSACTION;
INSERT INTO `ai_dungeon_boss` (`map`, `entry`, `name`) VALUES
(2994, 255997, '')
ON DUPLICATE KEY UPDATE `name` = IF(VALUES(`name`) <> '', VALUES(`name`), `name`);
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` >= 11;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` >= 11;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`) VALUES
('alcaz_prison', 0, 11, 'boss', 255997, -8797.000, 2965.600, 18.700, 20.000, 0, 0, 0, 0, '', 'boss'),
('alcaz_prison', 0, 12, 'pull', 0, -8766.600, 2965.250, 18.690, 20.200, 0, 0, 0, 0, '255995,255373,255309', 'pull group 5'),
('alcaz_prison', 0, 13, 'move', 0, -8791.200, 2955.700, 17.600, 0.000, 0, 0, 0, 0, '', 'pull group 6 approach'),
('alcaz_prison', 0, 14, 'pull', 0, -8794.170, 2921.080, 18.690, 10.000, 0, 0, 0, 0, '255995', 'pull group 6'),
('alcaz_prison', 0, 15, 'pull', 0, -8789.210, 2890.230, 18.690, 10.200, 0, 0, 0, 0, '255377,255995', 'pull group 7'),
('alcaz_prison', 0, 16, 'move', 0, -8774.631, 2888.787, 15.355, 0.000, 0, 0, 0, 0, '', 'pull group 8 approach'),
('alcaz_prison', 0, 17, 'pull', 0, -8766.320, 2885.340, 14.530, 17.000, 0, 0, 0, 0, '255309,255995,255377', 'pull group 8'),
('alcaz_prison', 0, 18, 'move', 0, -8760.020, 2888.252, 14.905, 0.000, 0, 0, 0, 0, '', 'pull group 9 approach'),
('alcaz_prison', 0, 19, 'pull', 0, -8736.020, 2888.250, 14.540, 18.200, 0, 0, 0, 0, '255377,255276,255367,255364', 'pull group 9'),
('alcaz_prison', 0, 20, 'pull', 0, -8763.070, 2868.890, 14.270, 10.000, 0, 0, 0, 0, '255377', 'pull group 10'),
('alcaz_prison', 0, 21, 'pull', 0, -8759.430, 2843.080, 13.280, 10.000, 0, 0, 0, 0, '255271', 'pull group 11'),
('alcaz_prison', 0, 22, 'pull', 0, -8773.440, 2856.000, 13.280, 10.000, 0, 0, 0, 0, '255271', 'pull group 12'),
('alcaz_prison', 0, 23, 'move', 0, -8754.209, 2849.463, 13.564, 0.000, 0, 0, 0, 0, '', 'boss approach'),
('alcaz_prison', 0, 24, 'boss', 256236, -8772.960, 2854.230, 13.191, 20.000, 0, 0, 0, 90, '', 'boss');
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) VALUES
('alcaz_prison', 0, 11, 0, 255997, -8797.000, 2965.600, 18.700, 'boss', ''),
('alcaz_prison', 0, 12, 0, 255995, -8756.800, 2967.770, 18.694, 'pack', ''),
('alcaz_prison', 0, 12, 1, 255995, -8765.680, 2962.570, 18.694, 'pack', ''),
('alcaz_prison', 0, 12, 2, 255373, -8769.310, 2961.400, 18.694, 'pack', ''),
('alcaz_prison', 0, 12, 3, 255995, -8765.710, 2970.250, 18.694, 'pack', ''),
('alcaz_prison', 0, 12, 4, 255309, -8775.520, 2964.240, 18.694, 'pack', ''),
('alcaz_prison', 0, 14, 0, 255995, -8794.170, 2921.080, 18.694, 'pack', ''),
('alcaz_prison', 0, 15, 0, 255377, -8789.080, 2890.340, 18.694, 'pack', ''),
('alcaz_prison', 0, 15, 1, 255995, -8789.350, 2890.120, 18.694, 'pack', ''),
('alcaz_prison', 0, 17, 0, 255309, -8773.210, 2886.410, 14.527, 'pack', ''),
('alcaz_prison', 0, 17, 1, 255995, -8764.200, 2886.160, 14.527, 'pack', ''),
('alcaz_prison', 0, 17, 2, 255377, -8761.540, 2883.460, 14.527, 'pack', ''),
('alcaz_prison', 0, 19, 0, 255377, -8744.120, 2888.210, 14.527, 'pack', ''),
('alcaz_prison', 0, 19, 1, 255276, -8734.280, 2885.520, 14.527, 'pack', ''),
('alcaz_prison', 0, 19, 2, 255367, -8732.330, 2888.230, 14.597, 'pack', ''),
('alcaz_prison', 0, 19, 3, 255364, -8733.350, 2891.050, 14.527, 'pack', ''),
('alcaz_prison', 0, 20, 0, 255377, -8763.070, 2868.890, 14.266, 'pack', ''),
('alcaz_prison', 0, 21, 0, 255271, -8759.430, 2843.080, 13.277, 'pack', ''),
('alcaz_prison', 0, 22, 0, 255271, -8773.440, 2856.000, 13.277, 'pack', ''),
('alcaz_prison', 0, 24, 0, 256236, -8772.960, 2854.230, 13.191, 'boss', '');
COMMIT;
