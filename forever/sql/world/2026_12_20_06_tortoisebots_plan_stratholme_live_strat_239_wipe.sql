-- Stratholme (live side) leg 2: the Defender-side pair 10425 + 10424 pulled from the ramp stand before the descent (TBF #1265, steps 238/239).
--
-- The walk down to group 0 (seq 21-23) and the plain group 0 pull (old seq 24, radius 12.1) took the Gallant 20054205 and its
-- mate with the Defender 20054166; the Gallant's lane passes 8.7 and 5.7 yd from the Sorcerer 20054168 (group 4, formation
-- 20054146), whose formation assists, so group 4 joined the group 0 fight and the party wiped at step 239. Fix: the pair is a
-- no-walk stand pull (flags 16785408) from the ramp stand of seq 20 (24 yd in shot), centred on its home 3552.18 -3028.45 125.00,
-- right after seq 20 and before the descent. Seq 21-40 shift +1 (the unit rows follow their pull row); group 0 keeps its three
-- other unit rows. The static trio then group 4 follow as before. No key changes.
-- Replays only leg 2 from seq 21: the step and unit rows are deleted and inserted again in one transaction (idempotent).
-- stratholme_live: map 329, 3 legs, 257 steps, 58 pull groups, 220 unit rows

START TRANSACTION;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 2 AND `seq` >= 21;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live' AND `leg` = 2 AND `seq` >= 21;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`) VALUES
('stratholme_live', 2, 21, 'pull', 0, 3552.180, -3028.450, 125.000, 3.000, 0, 0, 16785408, 0, '10425,10424', 'pull the pair 10425 + 10424 (Gallant 20054205 and its mate) from the ramp stand of seq 20, no walk, before the descent: group 0''s plain pull drew them and group 4''s sorcerer joined (step 239 wipes)'),
('stratholme_live', 2, 22, 'move', 0, 3555.200, -3037.066, 128.540, 0.000, 0, 0, 0, 0, '', 'path'),
('stratholme_live', 2, 23, 'move', 0, 3551.467, -3031.733, 125.607, 0.000, 0, 0, 0, 0, '', 'path'),
('stratholme_live', 2, 24, 'move', 0, 3542.630, -3020.910, 125.084, 0.000, 0, 0, 0, 0, '', 'to'),
('stratholme_live', 2, 25, 'pull', 0, 3550.780, -3017.710, 125.070, 12.100, 0, 0, 0, 0, '10421,10423,10390,10391', 'pull group 0 (the pair 10425 + 10424 is the stand pull of seq 21)'),
('stratholme_live', 2, 26, 'pull', 0, 3578.340, -2997.960, 125.080, 5.000, 0, 0, 0, 0, '10422,10423,10421', 'pull group 4 (20054146) right after group 0: its sorcerer joined the group 1 fight in strat-full2-0805 and strat-r20a (step 239, tank dead both times)'),
('stratholme_live', 2, 27, 'pull', 0, 3569.180, -2967.860, 125.080, 5.100, 0, 0, 0, 0, '10421,10423', 'pull group 3 (20054142), north of group 4, before group 1'),
('stratholme_live', 2, 28, 'pull', 0, 3544.780, -2988.550, 125.060, 5.800, 0, 0, 0, 0, '10423,10421,10424', 'pull group 1 (20054147) once groups 4 and 3 are dead: the nearest live pack is group 2, 23.6 yd off'),
('stratholme_live', 2, 29, 'pull', 0, 3530.350, -2963.970, 125.080, 6.400, 0, 0, 0, 0, '10421,10423', 'pull group 2 (20054140), the courtyard''s last'),
('stratholme_live', 2, 30, 'move', 0, 3556.000, -3017.866, 125.074, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_live', 2, 31, 'move', 0, 3562.667, -3008.000, 125.074, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_live', 2, 32, 'move', 0, 3572.533, -2994.400, 128.807, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_live', 2, 33, 'move', 0, 3573.600, -2992.267, 126.940, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_live', 2, 34, 'move', 0, 3572.267, -2988.533, 125.074, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_live', 2, 35, 'move', 0, 3570.933, -2986.667, 125.074, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_live', 2, 36, 'move', 0, 3569.333, -2984.533, 125.074, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_live', 2, 37, 'move', 0, 3546.933, -2975.467, 126.940, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_live', 2, 38, 'move', 0, 3545.333, -2974.400, 125.074, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_live', 2, 39, 'move', 0, 3544.000, -2971.200, 125.074, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_live', 2, 40, 'move', 0, 3545.067, -2965.333, 125.074, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_live', 2, 41, 'boss', 10997, 3573.570, -2937.310, 125.085, 0.000, 0, 0, 0, 0, '', 'boss');
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) VALUES
('stratholme_live', 2, 21, 0, 10425, 3551.270, -3029.280, 125.001, 'pack', ''),
('stratholme_live', 2, 21, 1, 10424, 3552.180, -3028.450, 125.001, 'pack', ''),
('stratholme_live', 2, 25, 0, 10421, 3542.630, -3020.910, 125.084, 'pack', ''),
('stratholme_live', 2, 25, 1, 10423, 3543.480, -3012.080, 125.083, 'pack', ''),
('stratholme_live', 2, 25, 2, 10421, 3545.780, -3017.460, 125.083, 'pack', ''),
('stratholme_live', 2, 26, 0, 10422, 3575.440, -2997.550, 125.085, 'pack', ''),
('stratholme_live', 2, 26, 1, 10423, 3581.630, -2996.540, 125.083, 'pack', ''),
('stratholme_live', 2, 26, 2, 10421, 3577.940, -2999.800, 125.085, 'pack', ''),
('stratholme_live', 2, 27, 0, 10421, 3565.130, -2968.240, 125.085, 'pack', ''),
('stratholme_live', 2, 27, 1, 10423, 3568.780, -2966.410, 125.084, 'pack', ''),
('stratholme_live', 2, 27, 2, 10421, 3573.640, -2968.940, 125.085, 'pack', ''),
('stratholme_live', 2, 28, 0, 10423, 3547.500, -2993.130, 125.084, 'pack', ''),
('stratholme_live', 2, 28, 1, 10421, 3543.100, -2989.670, 125.085, 'pack', ''),
('stratholme_live', 2, 28, 2, 10424, 3547.110, -2985.550, 124.999, 'pack', ''),
('stratholme_live', 2, 28, 3, 10421, 3541.420, -2985.850, 125.084, 'pack', ''),
('stratholme_live', 2, 29, 0, 10421, 3530.250, -2969.890, 125.085, 'pack', ''),
('stratholme_live', 2, 29, 1, 10421, 3527.380, -2966.050, 125.084, 'pack', ''),
('stratholme_live', 2, 29, 2, 10423, 3534.150, -2959.550, 125.083, 'pack', ''),
('stratholme_live', 2, 29, 3, 10423, 3529.630, -2960.390, 125.083, 'pack', ''),
('stratholme_live', 2, 41, 0, 10997, 3573.570, -2937.310, 125.085, 'boss', '');
COMMIT;
