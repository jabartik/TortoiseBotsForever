-- Stratholme (live side) leg 0: the hall's group-24 patrol pair dies first at its lane's east end, then group 39's east trio
-- before group 30.
--
-- Global step 166 (leg 0 seq 167, the hall's middle pair of pairs) failed three level-60 attempts (strat-r8b-1054: 12 deaths;
-- strat-r9b-1642: 8, two wipes; strat-r11p-2153: 8, one wipe): its stand has no sight, the tank opened 19-24 yd off it, 7-12 yd
-- from the group-24 pair's lane (10418 20054053 path 800540530, 10419 20054081 path 800540810, two nodes each, in step 5 yd
-- apart), and the pair joined; the 40 yd gate never clears while the lane runs through the pack.
-- The pair cannot be pulled alone: its west end is 2-4 yd from the static 10420 pair, its middle runs through the middle pair and
-- its east end lies inside the north trio. So the hall takes the north trio first from 3659 -3100, the pair as its own no-walk
-- stand pull shot only inside 8 yd of the east nodes, the middle pair with radius 21.5 (owning the lane's rest, so the gate can
-- only shoot 18.4 yd or more from every middle unit) and then the static 10420 pair.
-- At global step 207 group 30 (2x 10424, 10426 in an alcove) has no point 22-28 yd away with sight of its units (strat-r11p GM
-- probe: 0 of 42); its only opener sees it at 7.5-9 yd but stands 10.6 yd from group 39's east trio (formation 20054231), which
-- came along (strat-fall-2209: lead dead and 5 deaths; strat-r10a: the Inquisitor killed the priest). The trio is its own stand
-- pull from 3513.5 -3069, 0.8 yd from a point with no sight of group 30; group 30 keeps its old stand, nothing of group 39 within
-- 20 yd of the opener, and no pack is removed.
--
-- Idempotent: delete and insert by (plan, leg, seq); never edit this file once applied; add a newer migration.

-- stratholme_live: map 329, 3 legs, 255 steps, 59 pull groups, 221 unit rows
START TRANSACTION;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` BETWEEN 164 AND 176;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` BETWEEN 164 AND 176;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` BETWEEN 205 AND 206;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` BETWEEN 205 AND 206;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 209;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`) VALUES
('stratholme_live', 0, 164, 'move', 0, 3659.000, -3100.000, 134.333, 0.000, 0, 0, 0, 0, '', 'path to the pull stand'),
('stratholme_live', 0, 165, 'rest', 0, 3659.000, -3100.000, 134.333, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'),
('stratholme_live', 0, 166, 'move', 0, 3659.000, -3100.000, 134.333, 0.000, 0, 0, 0, 0, '', 'pull stand'),
('stratholme_live', 0, 167, 'pull', 0, 3643.977, -3074.867, 134.206, 5.500, 0, 0, 8192, 0, '10418,10419,10420', 'post-boss hall north trio (20054077); stand pull, the hall''s first: the 40 yd patrol gate holds it while the group-24 pair walks the west third of its lane (strat-r12)'),
('stratholme_live', 0, 168, 'rest', 0, 3659.000, -3100.000, 134.333, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'),
('stratholme_live', 0, 169, 'move', 0, 3659.000, -3100.000, 134.333, 0.000, 0, 0, 0, 0, '', 'pull stand'),
('stratholme_live', 0, 170, 'pull', 0, 3643.870, -3078.370, 134.121, 8.000, 0, 0, 16785408, 0, '10418,10419', 'group-24 patrol pair at its lane''s east end (paths 800540530, 800540810): stand pull, no walk; shot only within 8 yd of the east nodes, the middle pair''s 21.5 yd radius owns the rest of the lane (strat-r12)'),
('stratholme_live', 0, 171, 'rest', 0, 3659.000, -3100.000, 134.333, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'),
('stratholme_live', 0, 172, 'move', 0, 3652.000, -3106.400, 134.140, 0.000, 0, 0, 0, 0, '', 'pull stand'),
('stratholme_live', 0, 173, 'pull', 0, 3620.465, -3094.970, 134.165, 21.500, 0, 0, 8192, 0, '10418,10419', 'post-boss hall middle pair of pairs (20054068); stand pull after the patrol pair; radius 21.5 owns the pair''s lane up to the east nodes'' 8 yd (strat-r12)'),
('stratholme_live', 0, 174, 'rest', 0, 3652.000, -3106.400, 134.140, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'),
('stratholme_live', 0, 175, 'move', 0, 3646.000, -3114.000, 134.940, 0.000, 0, 0, 0, 0, '', 'pull stand'),
('stratholme_live', 0, 176, 'pull', 0, 3600.590, -3109.125, 134.163, 6.000, 0, 0, 8192, 0, '10420', 'pull group 24: the static 10420 pair (formation 20054089) at its spawn, stand pull from 3646 -3114; its two patrollers died at seq 170 (strat-r12)'),
('stratholme_live', 0, 205, 'move', 0, 3513.500, -3069.000, 135.080, 0.000, 0, 0, 0, 0, '', 'pull stand: group 39''s east trio, out of group 30''s sight (strat-r11p probe)'),
('stratholme_live', 0, 206, 'pull', 0, 3488.157, -3082.900, 135.052, 4.000, 0, 0, 8192, 0, '10424,10425', 'group 39''s east trio (formation 20054231) before group 30: stand pull; group 30''s only opener stood 10.6 yd from it (strat-r12)');
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) VALUES
('stratholme_live', 0, 167, 0, 10418, 3638.980, -3075.010, 134.205, 'pack', ''),
('stratholme_live', 0, 167, 1, 10419, 3646.460, -3076.750, 134.205, 'pack', ''),
('stratholme_live', 0, 167, 2, 10420, 3646.490, -3072.840, 134.207, 'pack', ''),
('stratholme_live', 0, 170, 0, 10418, 3602.040, -3104.570, 134.121, 'patrol', 'patroller 20054053 (path 800540530)'),
('stratholme_live', 0, 170, 1, 10419, 3604.930, -3108.860, 134.121, 'patrol', 'patroller 20054081 (path 800540810)'),
('stratholme_live', 0, 173, 0, 10418, 3623.200, -3100.300, 134.207, 'pack', ''),
('stratholme_live', 0, 173, 1, 10418, 3622.810, -3092.950, 134.124, 'pack', ''),
('stratholme_live', 0, 173, 2, 10419, 3616.100, -3091.500, 134.205, 'pack', ''),
('stratholme_live', 0, 173, 3, 10419, 3619.750, -3095.130, 134.124, 'pack', ''),
('stratholme_live', 0, 176, 0, 10420, 3599.280, -3107.910, 134.204, 'pack', ''),
('stratholme_live', 0, 176, 1, 10420, 3601.900, -3110.340, 134.122, 'pack', ''),
('stratholme_live', 0, 206, 0, 10424, 3490.270, -3084.980, 135.080, 'pack', ''),
('stratholme_live', 0, 206, 1, 10425, 3487.070, -3083.600, 134.997, 'pack', ''),
('stratholme_live', 0, 206, 2, 10424, 3487.130, -3080.120, 135.080, 'pack', ''),
('stratholme_live', 0, 209, 0, 11043, 3478.510, -3089.730, 136.629, 'pack', ''),
('stratholme_live', 0, 209, 1, 11043, 3473.060, -3093.760, 136.629, 'pack', ''),
('stratholme_live', 0, 209, 2, 10425, 3487.970, -3068.890, 135.002, 'pack', ''),
('stratholme_live', 0, 209, 3, 10424, 3486.690, -3069.450, 135.003, 'pack', ''),
('stratholme_live', 0, 209, 4, 10424, 3470.860, -3073.860, 135.088, 'pack', '');
COMMIT;
