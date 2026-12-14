-- Stratholme (undead side) after the strat-ud-s1/s2/s3 live sweeps (2026-12-13, level 60): four stands moved closer, two patrol rows swapped,
-- group 3 a stand pull from the north.
-- s1, step 50 (leg 0 group 4 with the pooled rare 10558): the formation lived but did not come within sight of the 3634 -3510 stand in 600 s three
--   times (28.6, 34.3 and 38.4 yd away), so the stand moves to the probed point 22.2, 24.6 and 27.0 yd from the three units.
-- s2, step 62: the Horror 20053943 (path 800539430) never came into shot in 387 s, its lane 24.9 yd off the 3566 -3442 stand; the stand moves to the
--   probed point 19.3 yd off the lane. Step 72's ghoul 20053676 (path 800536760) never came into shot in 368 s (its lane 25.9 yd off), then had no
--   line of sight 8.1 yd off, and the pack was not cleared 65.5 yd out; the ghoul 20053650 from the same stand went through. The two ghoul pulls swap
--   their patrollers: 20053650 first from the unchanged stand, 20053676 from the probed point 10.7 yd off its lane.
-- s3, step 166 (leg 1 group 3) was a plain pull walked into from the north: 11 units joined (the pack's seven wanderers, the patrol ghoul 20053290 whose
--   lane ends inside the pack, the citizens and group 4 at 16.7-20.6 yd off) and the run wiped (9 deaths, the tank twice), then the wipe return failed.
--   Group 3 is a stand pull from the rare's spot 3692.9 -3363.2 now: 24.7-34.6 yd from its seven units, 47.9 and 50.1 yd from group 4, 12.5-14.3 yd
--   from the citizens; the patroller 20053290 stays in its row (its lane's north end is 21 yd from the stand).
-- The waypoint paths 800539430, 800536760, 800536500, 803008360 and 800532900 equal the pinned paths-map329.tsv node for node; none of these
--   patrollers is pooled (the Hearthsinger 10558 is pool 25468, 1 of 4; Skul 10393 pool 32901).
-- Idempotent: UPDATE by (plan, leg, seq, kind) with fixed values, the leg 1 shift by DELETE + INSERT of fixed rows; never edit this file once applied;
--   add a newer migration.
-- stratholme_undead: map 329, 6 legs, 363 steps, 97 pull groups, 313 unit rows
START TRANSACTION;
UPDATE `ai_dungeon_step` SET `x` = 3620.000, `y` = -3498.000, `z` = 137.410
WHERE `plan` = 'stratholme_undead' AND `leg` = 0 AND `seq` = 47 AND `kind` = 'move';

UPDATE `ai_dungeon_step` SET `x` = 3620.000, `y` = -3498.000, `z` = 137.410
WHERE `plan` = 'stratholme_undead' AND `leg` = 0 AND `seq` = 48 AND `kind` = 'rest';

UPDATE `ai_dungeon_step` SET `x` = 3620.000, `y` = -3498.000, `z` = 137.410
WHERE `plan` = 'stratholme_undead' AND `leg` = 0 AND `seq` = 49 AND `kind` = 'move';

UPDATE `ai_dungeon_step` SET `comment` = 'pull group 4, with the rare 10558 (20057219, pool 1 of 4); stand pull from 3620 -3498 (strat-ud-s1: the 3634 -3510 stand never saw the formation)'
WHERE `plan` = 'stratholme_undead' AND `leg` = 0 AND `seq` = 50 AND `kind` = 'pull';

UPDATE `ai_dungeon_step` SET `x` = 3562.000, `y` = -3438.000, `z` = 137.330
WHERE `plan` = 'stratholme_undead' AND `leg` = 0 AND `seq` = 59 AND `kind` = 'move';

UPDATE `ai_dungeon_step` SET `x` = 3562.000, `y` = -3438.000, `z` = 137.330
WHERE `plan` = 'stratholme_undead' AND `leg` = 0 AND `seq` = 60 AND `kind` = 'rest';

UPDATE `ai_dungeon_step` SET `x` = 3562.000, `y` = -3438.000, `z` = 137.330
WHERE `plan` = 'stratholme_undead' AND `leg` = 0 AND `seq` = 61 AND `kind` = 'move';

UPDATE `ai_dungeon_step` SET `comment` = 'patrol horror 20053943: stand pull, centre on its loop node 19.3 yd from the stand (path 800539430) (strat-ud-s2: never in shot from 3566 -3442)'
WHERE `plan` = 'stratholme_undead' AND `leg` = 0 AND `seq` = 62 AND `kind` = 'pull';

UPDATE `ai_dungeon_step` SET `x` = 3562.000, `y` = -3438.000, `z` = 137.330
WHERE `plan` = 'stratholme_undead' AND `leg` = 0 AND `seq` = 63 AND `kind` = 'wait_clear';

UPDATE `ai_dungeon_step` SET `x` = 3543.170, `y` = -3421.470, `z` = 135.277, `comment` = 'patrol ghoul 20053650: stand pull, centre on its loop node 25.1 yd from the stand (path 800536500)'
WHERE `plan` = 'stratholme_undead' AND `leg` = 0 AND `seq` = 72 AND `kind` = 'pull';

UPDATE `ai_dungeon_step_unit` SET `x` = 3543.170, `y` = -3421.470, `z` = 135.277
WHERE `plan` = 'stratholme_undead' AND `leg` = 0 AND `seq` = 72 AND ABS(CAST(`idx` AS SIGNED) - 0) < 0.5;

UPDATE `ai_dungeon_step` SET `timeout_s` = 228, `comment` = 'wait for the patroller 20053650 (path 800536500): holds while its fight is within 8 yd of the stand, up to 228 s (the stand pull before it waits for the patroller to come into shot)'
WHERE `plan` = 'stratholme_undead' AND `leg` = 0 AND `seq` = 73 AND `kind` = 'wait_clear';

UPDATE `ai_dungeon_step` SET `x` = 3554.000, `y` = -3424.000, `z` = 136.790
WHERE `plan` = 'stratholme_undead' AND `leg` = 0 AND `seq` = 74 AND `kind` = 'move';

UPDATE `ai_dungeon_step` SET `x` = 3554.000, `y` = -3424.000, `z` = 136.790
WHERE `plan` = 'stratholme_undead' AND `leg` = 0 AND `seq` = 75 AND `kind` = 'rest';

UPDATE `ai_dungeon_step` SET `x` = 3554.000, `y` = -3424.000, `z` = 136.790
WHERE `plan` = 'stratholme_undead' AND `leg` = 0 AND `seq` = 76 AND `kind` = 'move';

UPDATE `ai_dungeon_step` SET `x` = 3544.560, `y` = -3418.900, `z` = 135.078, `comment` = 'patrol ghoul 20053676: stand pull, centre on its loop node 10.7 yd from the stand (path 800536760; strat-ud-s2: never in shot from 3562 -3438, 25.9 yd)'
WHERE `plan` = 'stratholme_undead' AND `leg` = 0 AND `seq` = 77 AND `kind` = 'pull';

UPDATE `ai_dungeon_step_unit` SET `x` = 3544.560, `y` = -3418.900, `z` = 135.078
WHERE `plan` = 'stratholme_undead' AND `leg` = 0 AND `seq` = 77 AND ABS(CAST(`idx` AS SIGNED) - 0) < 0.5;

UPDATE `ai_dungeon_step` SET `x` = 3554.000, `y` = -3424.000, `z` = 136.790, `timeout_s` = 151, `comment` = 'wait for the patroller 20053676 (path 800536760): holds while its fight is within 8 yd of the stand, up to 151 s (the stand pull before it waits for the patroller to come into shot)'
WHERE `plan` = 'stratholme_undead' AND `leg` = 0 AND `seq` = 78 AND `kind` = 'wait_clear';

DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_undead' AND `leg` = 1 AND `seq` >= 56;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_undead' AND `leg` = 1 AND `seq` >= 56;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`) VALUES
('stratholme_undead', 1, 56, 'move', 0, 3692.930, -3363.160, 130.753, 0.000, 0, 0, 0, 0, '', 'pull stand (group 3)'),
('stratholme_undead', 1, 57, 'rest', 0, 3692.930, -3363.160, 130.753, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'),
('stratholme_undead', 1, 58, 'pull', 0, 3694.190, -3393.390, 131.920, 8.300, 0, 0, 8192, 0, '10405,10390,10391,10381', 'pull group 3: stand pull from the rare''s spot 3692.9 -3363.2 (strat-ud-s3: the plain pull walked in and woke group 4 and the citizens, wipe)'),
('stratholme_undead', 1, 59, 'pull', 0, 3690.040, -3412.100, 133.130, 5.000, 0, 0, 0, 0, '10405', 'pull group 4'),
('stratholme_undead', 1, 60, 'pull', 0, 3715.360, -3438.740, 129.510, 5.000, 0, 0, 0, 0, '10405', 'pull group 2'),
('stratholme_undead', 1, 61, 'pull', 0, 3729.350, -3455.730, 130.310, 5.000, 0, 0, 0, 0, '10405', 'pull group 1'),
('stratholme_undead', 1, 62, 'move', 0, 3717.438, -3266.852, 129.536, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_undead', 1, 63, 'move', 0, 3709.000, -3269.067, 129.578, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_undead', 1, 64, 'move', 0, 3693.267, -3288.533, 129.011, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_undead', 1, 65, 'move', 0, 3693.867, -3299.000, 128.815, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_undead', 1, 66, 'move', 0, 3690.010, -3309.347, 127.596, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_undead', 1, 67, 'move', 0, 3680.200, -3321.333, 125.689, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_undead', 1, 68, 'move', 0, 3680.200, -3322.133, 125.512, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_undead', 1, 69, 'move', 0, 3680.467, -3328.000, 124.965, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_undead', 1, 70, 'move', 0, 3682.600, -3343.467, 126.156, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_undead', 1, 71, 'move', 0, 3690.002, -3353.524, 128.405, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_undead', 1, 72, 'move', 0, 3690.748, -3356.905, 129.816, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_undead', 1, 73, 'move', 0, 3696.348, -3375.572, 132.061, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_undead', 1, 74, 'move', 0, 3693.347, -3376.008, 131.175, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_undead', 1, 75, 'move', 0, 3714.771, -3433.519, 130.935, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_undead', 1, 76, 'move', 0, 3714.214, -3449.705, 130.099, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_undead', 1, 77, 'move', 0, 3708.867, -3476.000, 130.191, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_undead', 1, 78, 'move', 0, 3673.800, -3500.000, 136.154, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_undead', 1, 79, 'move', 0, 3654.600, -3526.933, 137.654, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_undead', 1, 80, 'move', 0, 3655.400, -3531.467, 138.277, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_undead', 1, 81, 'move', 0, 3667.400, -3568.000, 138.037, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_undead', 1, 82, 'move', 0, 3710.600, -3595.200, 141.444, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_undead', 1, 83, 'move', 0, 3716.428, -3598.215, 142.038, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_undead', 1, 84, 'move', 0, 3726.945, -3598.121, 142.674, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_undead', 1, 85, 'move', 0, 3755.933, -3588.000, 143.225, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_undead', 1, 86, 'move', 0, 3772.467, -3585.333, 142.864, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_undead', 1, 87, 'move', 0, 3778.772, -3586.748, 143.784, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_undead', 1, 88, 'move', 0, 3780.000, -3590.000, 144.390, 0.000, 0, 0, 0, 0, '', 'path to the pull stand'),
('stratholme_undead', 1, 89, 'rest', 0, 3780.000, -3590.000, 144.390, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'),
('stratholme_undead', 1, 90, 'move', 0, 3780.000, -3590.000, 144.390, 0.000, 0, 0, 0, 0, '', 'pull stand'),
('stratholme_undead', 1, 91, 'pull', 0, 3795.740, -3609.460, 145.251, 8.000, 0, 12, 8192, 0, '10411', 'patrol eye 20300838 (old leg 2 row 26): stand pull, centre on its loop node 25.0 yd from the stand (path 803008380)'),
('stratholme_undead', 1, 92, 'wait_clear', 0, 3780.000, -3590.000, 144.390, 8.000, 0, 0, 0, 600, '', 'wait for the patroller 20300838 (path 803008380): holds while its fight is within 8 yd of the stand, up to 600 s (the stand pull before it waits for the patroller to come into shot)'),
('stratholme_undead', 1, 93, 'move', 0, 3794.000, -3602.000, 145.420, 0.000, 0, 0, 0, 0, '', 'path to the pull stand'),
('stratholme_undead', 1, 94, 'rest', 0, 3794.000, -3602.000, 145.420, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'),
('stratholme_undead', 1, 95, 'move', 0, 3794.000, -3602.000, 145.420, 0.000, 0, 0, 0, 0, '', 'pull stand'),
('stratholme_undead', 1, 96, 'pull', 0, 3814.970, -3626.900, 145.382, 9.700, 0, 0, 8192, 0, '10413,10464', 'the pair 10413/10464 (old leg 3 pull group 10); stand pull'),
('stratholme_undead', 1, 97, 'move', 0, 3802.000, -3606.000, 146.100, 0.000, 0, 0, 0, 0, '', 'path to the pull stand'),
('stratholme_undead', 1, 98, 'rest', 0, 3802.000, -3606.000, 146.100, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'),
('stratholme_undead', 1, 99, 'move', 0, 3802.000, -3606.000, 146.100, 0.000, 0, 0, 0, 0, '', 'pull stand'),
('stratholme_undead', 1, 100, 'pull', 0, 3825.660, -3613.040, 145.322, 8.000, 0, 12, 8192, 0, '10408', 'patrol gargoyle 20053803: stand pull, centre on its loop node 24.7 yd from the stand (path 800538030)'),
('stratholme_undead', 1, 101, 'wait_clear', 0, 3802.000, -3606.000, 146.100, 8.000, 0, 0, 0, 203, '', 'wait for the patroller 20053803 (path 800538030): holds while its fight is within 8 yd of the stand, up to 203 s (the stand pull before it waits for the patroller to come into shot)'),
('stratholme_undead', 1, 102, 'move', 0, 3806.000, -3610.000, 145.900, 0.000, 0, 0, 0, 0, '', 'path to the pull stand'),
('stratholme_undead', 1, 103, 'rest', 0, 3806.000, -3610.000, 145.900, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'),
('stratholme_undead', 1, 104, 'move', 0, 3806.000, -3610.000, 145.900, 0.000, 0, 0, 0, 0, '', 'pull stand'),
('stratholme_undead', 1, 105, 'pull', 0, 3828.628, -3621.468, 145.532, 8.000, 0, 12, 8192, 0, '10408', 'patrol gargoyle 20053799 (old leg 3 row 8): stand pull, centre on its loop node 25.4 yd from the stand (path 800537990)'),
('stratholme_undead', 1, 106, 'wait_clear', 0, 3806.000, -3610.000, 145.900, 8.000, 0, 0, 0, 236, '', 'wait for the patroller 20053799 (path 800537990): holds while its fight is within 8 yd of the stand, up to 236 s (the stand pull before it waits for the patroller to come into shot)'),
('stratholme_undead', 1, 107, 'move', 0, 3808.000, -3614.000, 145.730, 0.000, 0, 0, 0, 0, '', 'path to the pull stand'),
('stratholme_undead', 1, 108, 'rest', 0, 3808.000, -3614.000, 145.730, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'),
('stratholme_undead', 1, 109, 'move', 0, 3808.000, -3614.000, 145.730, 0.000, 0, 0, 0, 0, '', 'pull stand'),
('stratholme_undead', 1, 110, 'pull', 0, 3825.287, -3631.775, 145.877, 8.000, 0, 12, 8192, 0, '10408', 'patrol gargoyle 20053801 (old leg 1 row 47): stand pull, centre on its loop node 24.8 yd from the stand (path 800538010)'),
('stratholme_undead', 1, 111, 'wait_clear', 0, 3808.000, -3614.000, 145.730, 8.000, 0, 0, 0, 149, '', 'wait for the patroller 20053801 (path 800538010): holds while its fight is within 8 yd of the stand, up to 149 s (the stand pull before it waits for the patroller to come into shot)'),
('stratholme_undead', 1, 112, 'move', 0, 3810.000, -3616.000, 145.620, 0.000, 0, 0, 0, 0, '', 'path to the pull stand'),
('stratholme_undead', 1, 113, 'rest', 0, 3810.000, -3616.000, 145.620, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'),
('stratholme_undead', 1, 114, 'move', 0, 3810.000, -3616.000, 145.620, 0.000, 0, 0, 0, 0, '', 'pull stand'),
('stratholme_undead', 1, 115, 'pull', 0, 3835.073, -3622.512, 145.708, 8.000, 0, 12, 8192, 0, '10409,10408,10809', 'patrol trio 20053805/20053806/20053807 (old leg 2 row 25): stand pull, centre on its loop node 25.9 yd from the stand (path 800538050)'),
('stratholme_undead', 1, 116, 'wait_clear', 0, 3810.000, -3616.000, 145.620, 8.000, 0, 0, 0, 476, '', 'wait for the patroller 20053805/20053806/20053807 (path 800538050): holds while its fight is within 8 yd of the stand, up to 476 s (the stand pull before it waits for the patroller to come into shot)'),
('stratholme_undead', 1, 117, 'move', 0, 3810.000, -3616.000, 145.620, 0.000, 0, 0, 0, 0, '', 'path to the pull stand'),
('stratholme_undead', 1, 118, 'rest', 0, 3810.000, -3616.000, 145.620, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'),
('stratholme_undead', 1, 119, 'move', 0, 3810.000, -3616.000, 145.620, 0.000, 0, 0, 0, 0, '', 'pull stand'),
('stratholme_undead', 1, 120, 'pull', 0, 3836.660, -3619.580, 145.114, 5.000, 0, 0, 8192, 0, '10463', 'pull group 18 (old leg 1 row 53); stand pull'),
('stratholme_undead', 1, 121, 'move', 0, 3812.000, -3614.000, 145.950, 0.000, 0, 0, 0, 0, '', 'path to the pull stand'),
('stratholme_undead', 1, 122, 'rest', 0, 3812.000, -3614.000, 145.950, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'),
('stratholme_undead', 1, 123, 'move', 0, 3812.000, -3614.000, 145.950, 0.000, 0, 0, 0, 0, '', 'pull stand'),
('stratholme_undead', 1, 124, 'pull', 0, 3832.487, -3590.917, 145.262, 5.000, 0, 0, 8192, 0, '10406,10407', 'pull group 16 (old leg 1 row 51); stand pull'),
('stratholme_undead', 1, 125, 'move', 0, 3824.000, -3614.000, 145.800, 0.000, 0, 0, 0, 0, '', 'path to the pull stand'),
('stratholme_undead', 1, 126, 'rest', 0, 3824.000, -3614.000, 145.800, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'),
('stratholme_undead', 1, 127, 'move', 0, 3824.000, -3614.000, 145.800, 0.000, 0, 0, 0, 0, '', 'pull stand'),
('stratholme_undead', 1, 128, 'pull', 0, 3853.560, -3612.300, 145.164, 5.000, 0, 0, 8192, 0, '10398,10400', 'pull group 19 (old leg 1 row 54); stand pull'),
('stratholme_undead', 1, 129, 'move', 0, 3830.000, -3606.000, 145.850, 0.000, 0, 0, 0, 0, '', 'path to the pull stand'),
('stratholme_undead', 1, 130, 'rest', 0, 3830.000, -3606.000, 145.850, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'),
('stratholme_undead', 1, 131, 'move', 0, 3830.000, -3606.000, 145.850, 0.000, 0, 0, 0, 0, '', 'pull stand'),
('stratholme_undead', 1, 132, 'pull', 0, 3857.670, -3586.820, 142.257, 6.100, 0, 0, 8192, 0, '10412,10463', 'pull group 15 (old leg 1 row 50); stand pull'),
('stratholme_undead', 1, 133, 'move', 0, 3846.000, -3590.000, 143.520, 0.000, 0, 0, 0, 0, '', 'path to the pull stand'),
('stratholme_undead', 1, 134, 'rest', 0, 3846.000, -3590.000, 143.520, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'),
('stratholme_undead', 1, 135, 'move', 0, 3846.000, -3590.000, 143.520, 0.000, 0, 0, 0, 0, '', 'pull stand'),
('stratholme_undead', 1, 136, 'pull', 0, 3872.365, -3565.960, 138.630, 9.100, 0, 0, 8192, 0, '10413,10464', 'pull group 13 (old leg 1 row 48); stand pull'),
('stratholme_undead', 1, 137, 'move', 0, 3848.000, -3588.000, 143.270, 0.000, 0, 0, 0, 0, '', 'path to the pull stand'),
('stratholme_undead', 1, 138, 'rest', 0, 3848.000, -3588.000, 143.270, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'),
('stratholme_undead', 1, 139, 'move', 0, 3848.000, -3588.000, 143.270, 0.000, 0, 0, 0, 0, '', 'pull stand'),
('stratholme_undead', 1, 140, 'pull', 0, 3854.747, -3557.100, 140.003, 5.000, 0, 0, 8192, 0, '10398,10412', 'pull group 14 (old leg 1 row 49); stand pull'),
('stratholme_undead', 1, 141, 'move', 0, 3866.000, -3566.000, 139.330, 0.000, 0, 0, 0, 0, '', 'path to the pull stand'),
('stratholme_undead', 1, 142, 'rest', 0, 3866.000, -3566.000, 139.330, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)'),
('stratholme_undead', 1, 143, 'move', 0, 3866.000, -3566.000, 139.330, 0.000, 0, 0, 0, 0, '', 'pull stand'),
('stratholme_undead', 1, 144, 'pull', 0, 3878.662, -3534.598, 138.515, 7.400, 0, 0, 8192, 0, '10398,10400,10413', 'pull group 12 (old leg 1 row 47), without its patrol gargoyle 20053801; stand pull'),
('stratholme_undead', 1, 145, 'move', 0, 3864.105, -3561.519, 139.079, 0.000, 0, 0, 0, 0, '', 'approach path'),
('stratholme_undead', 1, 146, 'boss', 10437, 3854.980, -3528.840, 144.293, 0.000, 0, 0, 262144, 0, '', 'boss'),
('stratholme_undead', 1, 147, 'wait_object', 175379, 3851.700, -3522.960, 144.213, 40.000, 0, 1, 0, 120, '', 'Wait for the scripted door to open'),
('stratholme_undead', 1, 148, 'pull', 0, 3838.870, -3498.280, 141.890, 8.900, 0, 0, 0, 0, '10399', 'pull group 11'),
('stratholme_undead', 1, 149, 'move', 0, 3852.695, -3526.748, 144.274, 0.000, 0, 0, 0, 0, '', 'approach path');
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) VALUES
('stratholme_undead', 1, 58, 0, 10391, 3693.510, -3391.120, 131.853, 'pack', ''),
('stratholme_undead', 1, 58, 1, 10391, 3692.670, -3397.770, 132.193, 'pack', ''),
('stratholme_undead', 1, 58, 2, 10390, 3698.260, -3396.780, 132.030, 'pack', ''),
('stratholme_undead', 1, 58, 3, 10390, 3692.790, -3387.900, 131.515, 'pack', ''),
('stratholme_undead', 1, 58, 4, 10381, 3688.140, -3393.810, 132.071, 'pack', ''),
('stratholme_undead', 1, 58, 5, 10381, 3689.050, -3388.880, 131.576, 'pack', ''),
('stratholme_undead', 1, 58, 6, 10381, 3701.040, -3390.680, 132.005, 'pack', ''),
('stratholme_undead', 1, 58, 7, 10405, 3720.410, -3467.630, 129.765, 'patrol', ''),
('stratholme_undead', 1, 59, 0, 10405, 3691.850, -3411.130, 133.070, 'pack', ''),
('stratholme_undead', 1, 59, 1, 10405, 3688.220, -3413.070, 133.199, 'pack', ''),
('stratholme_undead', 1, 60, 0, 10405, 3715.360, -3438.740, 129.506, 'pack', ''),
('stratholme_undead', 1, 61, 0, 10405, 3728.830, -3453.790, 130.257, 'pack', ''),
('stratholme_undead', 1, 61, 1, 10405, 3729.880, -3457.670, 130.372, 'pack', ''),
('stratholme_undead', 1, 91, 0, 10411, 4068.420, -3534.960, 122.797, 'patrol', ''),
('stratholme_undead', 1, 96, 0, 10413, 3823.520, -3625.720, 145.561, 'pack', ''),
('stratholme_undead', 1, 96, 1, 10464, 3806.420, -3628.080, 145.202, 'pack', ''),
('stratholme_undead', 1, 100, 0, 10408, 3824.230, -3617.320, 145.299, 'patrol', ''),
('stratholme_undead', 1, 105, 0, 10408, 3897.530, -3682.290, 141.720, 'patrol', ''),
('stratholme_undead', 1, 110, 0, 10408, 3872.850, -3525.790, 138.397, 'patrol', ''),
('stratholme_undead', 1, 115, 0, 10409, 4058.860, -3530.330, 122.247, 'patrol', ''),
('stratholme_undead', 1, 115, 1, 10408, 4058.860, -3530.330, 122.247, 'patrol', ''),
('stratholme_undead', 1, 115, 2, 10809, 4058.860, -3530.330, 122.247, 'patrol', ''),
('stratholme_undead', 1, 120, 0, 10463, 3836.660, -3619.580, 145.114, 'pack', ''),
('stratholme_undead', 1, 124, 0, 10406, 3835.020, -3591.730, 145.058, 'pack', ''),
('stratholme_undead', 1, 124, 1, 10407, 3832.020, -3588.270, 145.217, 'pack', ''),
('stratholme_undead', 1, 124, 2, 10407, 3830.420, -3592.750, 145.511, 'pack', ''),
('stratholme_undead', 1, 128, 0, 10398, 3854.300, -3609.990, 144.861, 'pack', ''),
('stratholme_undead', 1, 128, 1, 10400, 3852.820, -3614.610, 145.467, 'pack', ''),
('stratholme_undead', 1, 132, 0, 10412, 3853.990, -3590.340, 142.523, 'pack', ''),
('stratholme_undead', 1, 132, 1, 10463, 3861.350, -3583.300, 141.990, 'pack', ''),
('stratholme_undead', 1, 136, 0, 10413, 3869.790, -3573.630, 139.894, 'pack', ''),
('stratholme_undead', 1, 136, 1, 10464, 3874.940, -3558.290, 137.367, 'pack', ''),
('stratholme_undead', 1, 140, 0, 10412, 3855.540, -3557.050, 139.700, 'pack', ''),
('stratholme_undead', 1, 140, 1, 10398, 3855.520, -3560.360, 140.537, 'pack', ''),
('stratholme_undead', 1, 140, 2, 10398, 3853.180, -3553.890, 139.772, 'pack', ''),
('stratholme_undead', 1, 144, 0, 10400, 3874.310, -3530.610, 138.431, 'pack', ''),
('stratholme_undead', 1, 144, 1, 10398, 3881.510, -3529.740, 139.191, 'pack', ''),
('stratholme_undead', 1, 144, 2, 10413, 3873.090, -3535.470, 137.948, 'pack', ''),
('stratholme_undead', 1, 144, 3, 10398, 3884.310, -3536.340, 138.722, 'pack', ''),
('stratholme_undead', 1, 144, 4, 10400, 3880.090, -3540.830, 138.284, 'pack', ''),
('stratholme_undead', 1, 146, 0, 10437, 3854.980, -3528.840, 144.293, 'boss', ''),
('stratholme_undead', 1, 148, 0, 10399, 3839.720, -3500.140, 144.293, 'pack', ''),
('stratholme_undead', 1, 148, 1, 10399, 3843.420, -3492.810, 141.293, 'pack', ''),
('stratholme_undead', 1, 148, 2, 10399, 3831.760, -3498.690, 141.293, 'pack', ''),
('stratholme_undead', 1, 148, 3, 10399, 3832.500, -3503.440, 141.294, 'pack', ''),
('stratholme_undead', 1, 148, 4, 10399, 3846.930, -3496.300, 141.293, 'pack', '');
COMMIT;
