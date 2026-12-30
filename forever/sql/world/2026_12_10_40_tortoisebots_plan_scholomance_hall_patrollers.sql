-- scholomance: map 289, 11 legs, 625 steps, 125 pull groups, 363 unit rows
--
-- Live run scholo-full7-0835 (level 60) wiped twice at step 54: the step-53 stand on the stairs top (198.0 118.0 109.2) is
-- 15.5 yd from group 33's own wanderer 20048766, so the arrival started the fight off the row and the tank followed it to
-- the stair foot; after a resume the stand hold lifted and the fight moved into the ghoul room (6 wipes, 42 deaths, stopped).
-- The stairs top also sat 11.8-16.7 yd from three hall patrol lanes only leg 5 pulled (800913320, 800487840, 800487810).
-- Groups 30-32 move up four seqs (rows unchanged) so the three hall patrollers are pulled first, as one stand pull from the
-- south end of lane 800913320 (199.305 129.775 109.795: 25 yd or more from every other living creature, 27.6 yd from the
-- Necrofiend lanes). The group 33 stand moves into the hall (199.700 124.900 109.800: 22.3 yd from group 33, 27 yd or more from
-- everything else), and groups 34 and 35 become one stand pull from the same spot. Leg 5 seq 2/5/6 and leg 0 seq 74/78 keep
-- their rows for units still alive.
--
-- Idempotent: keyed by (plan, leg, seq, idx); never edit this file once applied; add a newer migration.

START TRANSACTION;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` >= 59 AND `seq` <= 68;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` >= 59 AND `seq` <= 68;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`) VALUES
('scholomance', 0, 59, 'move', 0, 209.846, 138.980, 109.729, 0.000, 0, 0, 0, 0, '', 'pull group 30 approach'),
('scholomance', 0, 60, 'pull', 0, 219.350, 122.530, 109.730, 5.000, 0, 0, 0, 0, '10477,10469', 'pull group 30'),
('scholomance', 0, 61, 'move', 0, 193.316, 128.512, 109.849, 0.000, 0, 0, 0, 0, '', 'pull group 31 approach'),
('scholomance', 0, 62, 'pull', 0, 172.770, 132.880, 109.650, 6.200, 0, 0, 0, 0, '10477,10487,10498,10469', 'pull group 31'),
('scholomance', 0, 63, 'move', 0, 186.863, 131.662, 109.772, 0.000, 0, 0, 0, 0, '', 'pull group 32 approach'),
('scholomance', 0, 64, 'pull', 0, 183.330, 115.030, 109.720, 5.000, 0, 0, 0, 0, '10469,10477,10498', 'pull group 32'),
('scholomance', 0, 65, 'move', 0, 199.305, 129.775, 109.795, 0.000, 0, 0, 0, 0, '', 'pull hall patrollers stand (south end of lane 800913320)'),
('scholomance', 0, 66, 'pull', 0, 199.150, 150.479, 109.795, 5.000, 0, 30, 8192, 0, '10487,10469', 'pull the hall patrollers 20091332, 20048784, 20048781 (lanes 800913320, 800487840, 800487810); stand pull from seq 65');
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) VALUES
('scholomance', 0, 60, 0, 10477, 215.032, 123.275, 109.733, 'pack', ''),
('scholomance', 0, 60, 1, 10477, 221.318, 123.231, 109.724, 'pack', ''),
('scholomance', 0, 60, 2, 10469, 221.687, 121.072, 109.723, 'pack', ''),
('scholomance', 0, 62, 0, 10477, 175.234, 136.705, 109.637, 'pack', ''),
('scholomance', 0, 62, 1, 10487, 173.160, 127.189, 109.709, 'pack', ''),
('scholomance', 0, 62, 2, 10498, 170.960, 132.657, 109.667, 'pack', ''),
('scholomance', 0, 62, 3, 10469, 171.380, 136.536, 109.638, 'pack', ''),
('scholomance', 0, 64, 0, 10469, 184.448, 116.570, 109.723, 'pack', ''),
('scholomance', 0, 64, 1, 10477, 181.724, 115.292, 109.723, 'pack', ''),
('scholomance', 0, 64, 2, 10498, 183.815, 113.239, 109.723, 'pack', ''),
('scholomance', 0, 66, 0, 10487, 198.665, 172.760, 109.879, 'pack', ''),
('scholomance', 0, 66, 1, 10469, 183.616, 150.862, 109.618, 'pack', ''),
('scholomance', 0, 66, 2, 10487, 177.948, 152.809, 109.523, 'pack', '');
UPDATE `ai_dungeon_step` SET `x` = 199.700, `y` = 124.900, `z` = 109.800,
`comment` = 'pull group 33 stand (in the hall, off the ghoul room)'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 69 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 199.700, `y` = 124.900, `z` = 109.800,
`comment` = 'pull groups 34-35 stand (the seq 69 stand)'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 71 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 199.700, `y` = 124.900, `z` = 109.800,
`comment` = 'pull group 35 approach (the seq 69 stand)'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 73 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 218.541, `y` = 99.641, `z` = 104.798, `radius` = 6.000,
`entries` = '10485,10481,10495', `param` = 30, `flags` = 8192,
`comment` = 'pull groups 34 and 35 (stand pull from seq 71)'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 72 AND `kind` = 'pull';
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 72 AND `idx` >= 3;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) VALUES
('scholomance', 0, 72, 3, 10485, 221.917, 96.405, 104.798, 'pack', ''),
('scholomance', 0, 72, 4, 10481, 221.917, 96.405, 104.798, 'pack', ''),
('scholomance', 0, 72, 5, 10481, 221.956, 103.890, 104.798, 'pack', ''),
('scholomance', 0, 72, 6, 10495, 221.956, 103.890, 104.798, 'pack', '');
COMMIT;
