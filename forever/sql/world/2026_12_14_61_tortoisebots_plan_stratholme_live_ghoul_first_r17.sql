-- Stratholme (live side) leg 0 after the strat-full2-0805 run (level 60, steps 0-13 clean): the patrol ghoul 20053650 whose lap
-- crosses pull group 2's corner died inside the group 2 fight, and its own stand pull at step 18 then found its spawn dead.
-- Step 14 (pull group 2, formation 20052191: 3x 10382, 2x 10390, 2x 10391, centre 3481.259 -3374.317, 30-36 yd from the stand
-- 3451.0 -3388.0) opened with no line-of-sight point (67 of 77 candidate points seen by a shooter) and released on the tank's low
-- health after 9 s; the tank, the healer and the mage died to three different Mangled Cadavers within ~80 s. The ghoul's lap
-- (path 800536500, 39 nodes) passes 7.4 yd from the group's centre and 9.4 yd from this stand, so it joined and died there.
-- The order changes: the ghoul's stand pull (from the same stand, its loop node 9.4 yd out) and its wait_clear go first, then a
-- full rest at the stand and pull group 2. 6 step rows reordered, none added or removed.
-- Idempotent: DELETE + INSERT of fixed rows of leg 0 seq 14-19; never edit this file once applied; add a newer migration.
-- stratholme_live: map 329, 3 legs, 255 steps, 59 pull groups, 221 unit rows
START TRANSACTION;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` BETWEEN 14 AND 19;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` BETWEEN 14 AND 19;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`) VALUES
('stratholme_live', 0, 14, 'pull', 0, 3459.710, -3384.540, 138.997, 8.000, 0, 12, 8192, 0, '10405', 'patrol ghoul loop (20053650): stand pull before group 2, centre on its loop node 9.4 yd from the stand (path 800536500; strat-full2-0805 step 14: its lap passes 7.4 yd from group 2 and 9.4 yd from the stand, and it died in that fight)'),
('stratholme_live', 0, 15, 'wait_clear', 0, 3451.000, -3388.000, 140.892, 8.000, 0, 0, 0, 228, '', 'wait for the patroller 20053650 (path 800536500): its stand pull goes out within a loop; the wait holds up to 228 s'),
('stratholme_live', 0, 16, 'move', 0, 3451.000, -3388.000, 140.892, 0.000, 0, 0, 0, 0, '', 'path to the pull stand'),
('stratholme_live', 0, 17, 'rest', 0, 3451.000, -3388.000, 140.892, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'),
('stratholme_live', 0, 18, 'move', 0, 3451.000, -3388.000, 140.892, 0.000, 0, 0, 0, 0, '', 'pull stand'),
('stratholme_live', 0, 19, 'pull', 0, 3481.259, -3374.317, 135.432, 11.700, 0, 0, 8192, 0, '10382,10390,10391', 'pull group 2; stand pull, after the patrol ghoul 20053650 (strat-full2-0805 step 14)');
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) VALUES
('stratholme_live', 0, 14, 0, 10405, 3543.170, -3421.470, 135.277, 'pack', ''),
('stratholme_live', 0, 19, 0, 10382, 3485.150, -3381.470, 135.300, 'pack', ''),
('stratholme_live', 0, 19, 1, 10382, 3486.320, -3371.740, 135.100, 'pack', ''),
('stratholme_live', 0, 19, 2, 10382, 3485.490, -3376.240, 135.066, 'pack', ''),
('stratholme_live', 0, 19, 3, 10390, 3470.550, -3371.270, 136.552, 'pack', ''),
('stratholme_live', 0, 19, 4, 10390, 3485.490, -3376.240, 135.066, 'pack', ''),
('stratholme_live', 0, 19, 5, 10391, 3475.460, -3370.810, 135.877, 'pack', ''),
('stratholme_live', 0, 19, 6, 10391, 3480.350, -3372.450, 135.065, 'pack', '');
COMMIT;
