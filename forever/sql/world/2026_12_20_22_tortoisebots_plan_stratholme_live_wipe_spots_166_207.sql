-- Stratholme (live side), leg 0: the two wipe spots of the full run 1 of 2026-12-20 (TBF #1265, live steps 166 and 207). NOT LIVE-PROVED design.
--
-- Spot 1, seq 167/171 (post-boss hall): the north trio (10418 + 10419 + 10420, spawn 20054077, 3639 -3075) was plain-pulled first. Three wipes at
-- 3630-3637 -3085..-3091, i.e. 8-14 yd from the four middle formations (10418 x2 and the two Conjurors 10419 at 3616-3623 -3091..-3100, now the unit rows of seq 171),
-- which sat alive and unpulled and joined the fight; the party won only on the 4th try. Fix: the two pull rows swap contents. The middle formations go first
-- (seq 167, the old 171 row: 3620.465 -3094.97 r6.5, plain, entries 10418,10419) and the trio second (seq 171: 3643.977 -3074.867 r5.5, plain, 10418,10419,10420).
-- The stand rows 166/168/169/170 stay. The lane pair (20054053/081, lap 3602 -3104 to 3645 -3080) still crosses both spots; it is pulled at seq 175 as before.
-- Spot 2, seq 205-208 (group 30, Gallants 20054221/222 + Inquisitor 20054236): the stand pull from 3518.6 -3069.5 had the party fight on the stand (the lap lane of the
-- group 27 patroller 20054227 passes 4 yd from it) and wiped all five (self-recovered, won on the retry). Fix: the pull gets the fight-back flag (stand + no-walk +
-- fight-back, 83894272, as the west pair at seq 189) and the rest row 206 moves to the proven 3543 -3070 rest point (seq 201/202), the fight-back target.
-- Steps 176-186 are not touched. Replays leg 0 seq 167-171 and 205-208 (generated rows, DELETE + INSERT in one transaction: idempotent).
-- stratholme_live: map 329, 3 legs, 257 steps, 58 pull groups, 221 unit rows

START TRANSACTION;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` BETWEEN 167 AND 171;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` BETWEEN 167 AND 171;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`) VALUES
('stratholme_live', 0, 167, 'pull', 0, 3620.465, -3094.970, 134.165, 6.500, 0, 0, 0, 0, '10418,10419', 'post-boss hall middle formations (20054068/071/084/085) FIRST, plain pull, before the north trio: the trio fight at 3630 -3091 drew them, wipe x3 (full run 1 step 166; not live-proved)'),
('stratholme_live', 0, 168, 'move', 0, 3659.000, -3100.000, 134.333, 0.000, 0, 0, 0, 0, '', 'path to the pull stand'),
('stratholme_live', 0, 169, 'rest', 0, 3659.000, -3100.000, 134.333, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'),
('stratholme_live', 0, 170, 'move', 0, 3659.000, -3100.000, 134.333, 0.000, 0, 0, 0, 0, '', 'pull stand'),
('stratholme_live', 0, 171, 'pull', 0, 3643.977, -3074.867, 134.206, 5.500, 0, 0, 0, 0, '10418,10419,10420', 'post-boss hall north trio (20054077): plain pull AFTER the middle formations of seq 167 are dead; the lane pair ends at the trio and the stand gate paused at 115 s (strat-r20a step 166), so it stays plain (not live-proved)');
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) VALUES
('stratholme_live', 0, 167, 0, 10418, 3623.200, -3100.300, 134.207, 'pack', ''),
('stratholme_live', 0, 167, 1, 10418, 3622.810, -3092.950, 134.124, 'pack', ''),
('stratholme_live', 0, 167, 2, 10419, 3616.100, -3091.500, 134.205, 'pack', ''),
('stratholme_live', 0, 167, 3, 10419, 3619.750, -3095.130, 134.124, 'pack', ''),
('stratholme_live', 0, 171, 0, 10418, 3638.980, -3075.010, 134.205, 'pack', ''),
('stratholme_live', 0, 171, 1, 10419, 3646.460, -3076.750, 134.205, 'pack', ''),
('stratholme_live', 0, 171, 2, 10420, 3646.490, -3072.840, 134.207, 'pack', '');
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` BETWEEN 205 AND 208;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` BETWEEN 205 AND 208;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`) VALUES
('stratholme_live', 0, 205, 'move', 0, 3543.000, -3070.000, 135.495, 0.000, 0, 0, 0, 0, '', 'path to the fight point of group 30 (fight-back target, the group 27 rest point)'),
('stratholme_live', 0, 206, 'rest', 0, 3543.000, -3070.000, 135.495, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines on the fight point: group 30 is fought here, 40 yd from the groups 39/40 and off the lap lane of 20054227 (full run 1, step 207: the stand fight wiped all five)'),
('stratholme_live', 0, 207, 'move', 0, 3518.574, -3069.514, 135.740, 0.000, 0, 0, 0, 0, '', 'pull stand for group 30 (in shot of the pack, 29 yd)'),
('stratholme_live', 0, 208, 'pull', 0, 3503.820, -3094.523, 135.751, 5.000, 0, 0, 83894272, 0, '10424,10426', 'pull group 30: no-walk stand pull from 3518.6 -3069.5, fought back at the 3543 -3070 rest point of seq 206 (full run 1, step 207 wiped the party at the stand; not live-proved)');
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) VALUES
('stratholme_live', 0, 208, 0, 10424, 3500.780, -3094.380, 135.751, 'pack', ''),
('stratholme_live', 0, 208, 1, 10424, 3506.840, -3093.610, 135.751, 'pack', ''),
('stratholme_live', 0, 208, 2, 10426, 3503.840, -3095.580, 135.751, 'pack', '');
COMMIT;
