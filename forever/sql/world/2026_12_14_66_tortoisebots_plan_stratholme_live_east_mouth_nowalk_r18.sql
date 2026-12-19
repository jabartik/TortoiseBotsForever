-- Stratholme (live side) leg 0 after the strat-full2-0805 run (level 60): the post-boss hall's east mouth pack (global step 162,
-- leg 0 seq 163, formation 20054055: 2x 10418, 2x 10420) becomes a no-walk stand pull from a stand 4.5 yd nearer the pack.
-- At step 162 the patrol gate held 610 s on the hall's group-24 patrol pair (10418 on path 800540530, 10419 on path 800540810),
-- whose lanes come within 30 yd of the pull's way, then paused; the resume pulled the row as a plain pull, the tank walked into
-- the north trio (formation 20054077 by 3646 -3077) and the tank, the mage and the priest died to Crimson Guardsmen and a Conjuror.
-- The pair cannot be pulled alone (its east node is 4 yd from the north trio, its middle crosses the middle pair, its west end is
-- 2-4 yd from the static 10420 pair), so with kPlanFlagStandPullNoWalk a pause's resume waits another window at the stand instead of
-- a plain pull. The old stand 3650 -3121 had two units at 30.5 and 32.0 yd (out of the tank's 29 yd shot, which a no-walk row
-- pauses on); the new stand 3651.671 -3116.822 is 21.7-27.5 yd from the four units, 33.4 yd and more from both lanes, 40 yd from the trio.
-- Idempotent: DELETE + INSERT of fixed rows of leg 0 seq 160-163; never edit this file once applied; add a newer migration.
-- stratholme_live: map 329, 3 legs, 255 steps, 59 pull groups, 221 unit rows
START TRANSACTION;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` BETWEEN 160 AND 163;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` BETWEEN 160 AND 163;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`) VALUES
('stratholme_live', 0, 160, 'move', 0, 3651.671, -3116.822, 134.940, 0.000, 0, 0, 0, 0, '', 'path to the pull stand'),
('stratholme_live', 0, 161, 'rest', 0, 3651.671, -3116.822, 134.940, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'),
('stratholme_live', 0, 162, 'move', 0, 3651.671, -3116.822, 134.940, 0.000, 0, 0, 0, 0, '', 'pull stand'),
('stratholme_live', 0, 163, 'pull', 0, 3660.930, -3093.673, 134.200, 5.000, 0, 0, 16785408, 0, '10418,10420', 'post-boss hall east mouth (20054055); stand pull, no walk: shot from 3651.7 -3116.8 (21.7-27.5 yd to its units), never a plain pull (strat-full2-0805 step 162: paused 610 s on the hall''s patrol pair, the resume walked the tank into the north trio: 3 dead)');
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) VALUES
('stratholme_live', 0, 163, 0, 10418, 3660.570, -3096.980, 134.200, 'pack', ''),
('stratholme_live', 0, 163, 1, 10418, 3658.140, -3092.850, 134.200, 'pack', ''),
('stratholme_live', 0, 163, 2, 10420, 3663.410, -3093.630, 134.200, 'pack', ''),
('stratholme_live', 0, 163, 3, 10420, 3661.600, -3091.230, 134.200, 'pack', '');
COMMIT;
