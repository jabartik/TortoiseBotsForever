-- scholomance: map 289, 11 legs, 638 steps, 125 pull groups, 363 unit rows
--
-- The scholo-r3a run (level 60) stopped at step 20 (leg 0 seq 28): the round 3 stand pull of the Necrofiend 20048794
-- from the south doorway 261.900 64.900 110.030 waited 81 s, since its lane passes 26.8-33.7 yd from that point and
-- the shot needs 28.5 yd or less (a 1.7 yd window, lost with any tank offset or door-frame sight cut); both resumes
-- then held because the walk back would have entered group 12's live Necrolyte 10476 at 20.6 yd. Group 12 now goes
-- first from the doorway (20.6-22.9 yd, 13.9 yd or more from the Necrofiend at either lane end: outside the 10 yd call
-- for help), then the Necrofiend from the dead lane guard 20048975's lane node 261.790 69.580 109.973 (22.1-30.1 yd
-- from lane 800487940), then group 13 from the same node; group 13 goes last because it is 9.1 yd from the west end.
--
-- The scholo-r2a run stopped at step 304 (leg 3 seq 34): the walk 251.733 41.333 -> 213.331 9.321 116.575 ended 1.1 yd
-- from group 3's Spectral Researcher 20091381, 3.1 and 5.1 yd from its Guard and Neophyte, and the fight woken there
-- wiped the party twice. Groups 4 and 3 are now stand pulls from the dead 20048840 spawn 232.433 0.477 115.791
-- (16.5-21.8 and 21.8-26.0 yd, 26.4 yd or more from the Researcher lane 800913510), groups 0 and 1 from the existing
-- path point 224.000 -4.000 115.862, and group 2 stays a plain pull, last.
--
-- Idempotent: UPDATE by (plan, leg, seq, kind) with fixed values and DELETE + INSERT of the unit rows of leg 0 seq 28-32
-- and leg 3 seq 34-40; never edit this file once applied; add a newer migration.

START TRANSACTION;
UPDATE `ai_dungeon_step` SET `x` = 261.900, `y` = 64.900, `z` = 110.030,
`comment` = 'pull group 12 stand (the south doorway: 20.6-22.9 yd from group 12)'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 27 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 278.330, `y` = 79.410, `z` = 109.960, `radius` = 5.000, `param` = 30, `flags` = 8192,
`entries` = '10476,11258,11582',
`comment` = 'pull group 12; stand pull from seq 27 (the param-30 hold sends the shot while the Necrofiend is at a lane end, 13.9 yd or more from group 12)'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 28 AND `kind` = 'pull';
UPDATE `ai_dungeon_step` SET `x` = 261.790, `y` = 69.580, `z` = 109.973,
`comment` = 'pull group 14 stand (the dead lane guard''s lane node: 22.1-30.1 yd from the Necrofiend lane 800487940; the doorway was 26.8-33.7 yd from it and never in shot, scholo-r3a step 20)'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 29 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 247.550, `y` = 91.340, `z` = 110.060, `radius` = 5.000, `param` = 30, `flags` = 8192,
`entries` = '11551',
`comment` = 'pull group 14, the Necrofiend 20048794 on lane 800487940: stand pull from seq 29 (group 12 dead)'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 30 AND `kind` = 'pull';
UPDATE `ai_dungeon_step` SET `x` = 261.790, `y` = 69.580, `z` = 109.973,
`comment` = 'pull group 13 stand (18.8-22.4 yd from group 13; groups 15 and 16 32.3 yd or more)'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 31 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 244.620, `y` = 81.370, `z` = 110.050, `radius` = 5.000, `param` = 30, `flags` = 8192,
`entries` = '11258,11582,10476', `comment` = 'pull group 13; stand pull from seq 31'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 32 AND `kind` = 'pull';
UPDATE `ai_dungeon_step` SET `x` = 232.433, `y` = 0.477, `z` = 115.791,
`comment` = 'pull groups 4 and 3 stand (leg 2 group 0''s dead Neophyte spawn: 16.5-21.8 yd from group 4, 21.8-26.0 yd from group 3, 26.4 yd or more from the Researcher lane 800913510; scholo-r2a step 304: the old 213.3 9.3 point stood 1.1 yd from group 3)'
WHERE `plan` = 'scholomance' AND `leg` = 3 AND `seq` = 34 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `kind` = 'pull', `x` = 220.360, `y` = -13.120, `z` = 115.790, `radius` = 6.700,
`param` = 30, `flags` = 8192, `entries` = '10470,10471', `comment` = 'pull group 4; stand pull from seq 34'
WHERE `plan` = 'scholomance' AND `leg` = 3 AND `seq` = 35 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 210.870, `y` = 10.070, `z` = 115.790, `radius` = 5.000, `param` = 30, `flags` = 8192,
`entries` = '10470,10499,10489', `comment` = 'pull group 3; stand pull from seq 34'
WHERE `plan` = 'scholomance' AND `leg` = 3 AND `seq` = 36 AND `kind` = 'pull';
UPDATE `ai_dungeon_step` SET `kind` = 'move', `x` = 224.000, `y` = -4.000, `z` = 115.862, `param` = 0,
`flags` = 0, `entries` = '', `radius` = 0.000,
`comment` = 'pull groups 0 and 1 stand (groups 3 and 4 dead: 17.3 yd or more from the Researcher lane 800913510, 20.1-30.2 yd from group 1, 34.4 yd from group 2)'
WHERE `plan` = 'scholomance' AND `leg` = 3 AND `seq` = 37 AND `kind` = 'pull';
UPDATE `ai_dungeon_step` SET `x` = 192.670, `y` = -7.900, `z` = 115.700, `radius` = 5.000, `param` = 30, `flags` = 8192,
`entries` = '10499',
`comment` = 'pull group 0, the Spectral Researcher 20091351 on lane 800913510: stand pull from seq 37'
WHERE `plan` = 'scholomance' AND `leg` = 3 AND `seq` = 38 AND `kind` = 'pull';
UPDATE `ai_dungeon_step` SET `x` = 199.480, `y` = -7.710, `z` = 115.790, `radius` = 6.800, `param` = 30, `flags` = 8192,
`entries` = '10470,10471', `comment` = 'pull group 1; stand pull from seq 37'
WHERE `plan` = 'scholomance' AND `leg` = 3 AND `seq` = 39 AND `kind` = 'pull';
UPDATE `ai_dungeon_step` SET `x` = 196.070, `y` = 17.920, `z` = 115.060, `radius` = 5.000, `param` = 0, `flags` = 0,
`entries` = '10499,10471', `comment` = 'pull group 2'
WHERE `plan` = 'scholomance' AND `leg` = 3 AND `seq` = 40 AND `kind` = 'pull';
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` BETWEEN 28 AND 32;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'scholomance' AND `leg` = 3 AND `seq` BETWEEN 34 AND 40;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) VALUES
('scholomance', 0, 28, 0, 10476, 277.33, 78.484, 109.982, 'pack', ''),
('scholomance', 0, 28, 1, 11258, 277.681, 80.837, 110.067, 'pack', ''),
('scholomance', 0, 28, 2, 11582, 279.979, 78.909, 109.842, 'pack', ''),
('scholomance', 0, 30, 0, 11551, 247.555, 91.343, 110.055, 'pack', ''),
('scholomance', 0, 32, 0, 11258, 246.487, 80.575, 110.173, 'pack', ''),
('scholomance', 0, 32, 1, 11582, 243.487, 80.575, 110.055, 'pack', ''),
('scholomance', 0, 32, 2, 10476, 243.871, 82.969, 109.917, 'pack', ''),
('scholomance', 3, 35, 0, 10470, 217.224, -7.797, 115.791, 'pack', ''),
('scholomance', 3, 35, 1, 10471, 218.686, -8.559, 115.791, 'pack', ''),
('scholomance', 3, 35, 2, 10471, 221.768, -18.484, 115.791, 'pack', ''),
('scholomance', 3, 35, 3, 10470, 223.767, -17.651, 115.791, 'pack', ''),
('scholomance', 3, 36, 0, 10470, 209.375, 12.437, 115.791, 'pack', ''),
('scholomance', 3, 36, 1, 10499, 212.651, 9.727, 115.791, 'pack', ''),
('scholomance', 3, 36, 2, 10489, 210.576, 8.043, 115.791, 'pack', ''),
('scholomance', 3, 38, 0, 10499, 192.673, -7.899, 115.703, 'pack', ''),
('scholomance', 3, 39, 0, 10470, 193.834, -5.095, 115.791, 'pack', ''),
('scholomance', 3, 39, 1, 10471, 195.37, -2.934, 115.791, 'pack', ''),
('scholomance', 3, 39, 2, 10470, 202.461, -9.188, 115.791, 'pack', ''),
('scholomance', 3, 39, 3, 10471, 204.741, -9.727, 115.791, 'pack', ''),
('scholomance', 3, 39, 4, 10470, 200.975, -11.622, 115.791, 'pack', ''),
('scholomance', 3, 40, 0, 10499, 196.108, 16.179, 115.079, 'pack', ''),
('scholomance', 3, 40, 1, 10471, 196.023, 19.662, 115.048, 'pack', '');
COMMIT;
