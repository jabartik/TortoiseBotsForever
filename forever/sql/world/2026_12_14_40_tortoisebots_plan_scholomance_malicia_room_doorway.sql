-- scholomance: map 289, 11 legs, 638 steps, 125 pull groups, 363 unit rows
--
-- Live run scholo-r1a (level 60, StandPullPreCc=0, StallGuards=1, DungeonRunLosPull=1): steps 0-19 clean; at step 20 (leg 0
-- seq 28) the plain pull of group 12 lost the tank in every round, killed by the Necrolyte 10476, the Risen Guard 10489 and
-- the Dark Summoner 11582 at 245-277 / 77-121: 29 member deaths, three wipes, stopped. The room's two patrollers were still
-- alive then: the Necrofiend 20048794 on lane 800487940 (y 92, 14 yd from group 12 and 10 yd from group 13, between every
-- pack of the south half) and the Risen Guard 20048789 on loop 800487890 (the north half, 10-12 yd from groups 15-19); the
-- plan pulled them only at steps 24 and 32.
-- Leg 0 seq 27-40 now pulls group 14 (the Necrofiend) first from the south doorway 261.900 64.900 110.030 (the south door
-- object's floor, GO 175613: 26.8-33.7 yd from the lane, 20.6 yd or more from groups 12 and 13), then groups 12 and 13 from
-- the same doorway, then group 18 (the Risen Guard) from 261.900 86.000 109.971 on the dead Necrofiend's lane (25.5 yd from
-- the guard loop, 18.4 yd or more from groups 15 and 16), then groups 15-17 as before; four plain pulls became stand pulls
-- (param 30, flags 8192) and moved.
-- Leg 0 seq 45 stands at the probed 255.000 140.000 110.000, in sight of all three units of groups 21-23 (the old
-- 260.9 130.6 stand saw none of 10477, 10469 and 10498); the pull row is unchanged.
--
-- Idempotent: UPDATE by (plan, leg, seq, kind) with fixed values and DELETE + INSERT of the unit rows of leg 0 seq 28-40;
-- never edit this file once applied; add a newer migration.

START TRANSACTION;
UPDATE `ai_dungeon_step` SET `x` = 261.900, `y` = 64.900, `z` = 110.030,
`comment` = 'pull group 14 stand (the south doorway: 26.8 yd from the Necrofiend lane 800487940, 22.0 yd or more from groups 12 and 13; scholo-r1a step 20)'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 27 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 247.550, `y` = 91.340, `z` = 110.060, `radius` = 5.000, `param` = 30, `flags` = 8192,
`entries` = '11551', `comment` = 'pull group 14, the Necrofiend 20048794 on lane 800487940: stand pull from seq 27, before the packs it walks between'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 28 AND `kind` = 'pull';
UPDATE `ai_dungeon_step` SET `x` = 261.900, `y` = 64.900, `z` = 110.030,
`comment` = 'pull group 12 stand (the south doorway)'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 29 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 278.330, `y` = 79.410, `z` = 109.960, `radius` = 5.000, `param` = 30, `flags` = 8192,
`entries` = '10476,11258,11582', `comment` = 'pull group 12; stand pull from seq 29 (scholo-r1a step 20: the plain pull met the room''s patrollers)'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 30 AND `kind` = 'pull';
UPDATE `ai_dungeon_step` SET `x` = 261.900, `y` = 64.900, `z` = 110.030,
`comment` = 'pull group 13 stand (the south doorway)'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 31 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 244.620, `y` = 81.370, `z` = 110.050, `radius` = 5.000, `param` = 30, `flags` = 8192,
`entries` = '11258,11582,10476', `comment` = 'pull group 13; stand pull from seq 31'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 32 AND `kind` = 'pull';
UPDATE `ai_dungeon_step` SET `x` = 261.900, `y` = 86.000, `z` = 109.971,
`comment` = 'pull group 18 stand (the cleared south half: 25.5 yd from the Risen Guard loop 800487890, 18.4 yd or more from groups 15 and 16)'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 33 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 281.940, `y` = 121.340, `z` = 109.970, `radius` = 5.000, `param` = 30, `flags` = 8192,
`entries` = '10489', `comment` = 'pull group 18, the Risen Guard 20048789 on loop 800487890: stand pull from seq 33, before the packs it walks around'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 34 AND `kind` = 'pull';
UPDATE `ai_dungeon_step` SET `x` = 257.057, `y` = 103.970, `z` = 110.039,
`comment` = 'pull group 15 approach'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 35 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 275.030, `y` = 103.030, `z` = 110.030, `radius` = 5.000, `param` = 0, `flags` = 0,
`entries` = '11582,10476,11258', `comment` = 'pull group 15'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 36 AND `kind` = 'pull';
UPDATE `ai_dungeon_step` SET `x` = 266.226, `y` = 101.129, `z` = 109.889,
`comment` = 'pull group 16 approach'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 37 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 247.230, `y` = 101.130, `z` = 110.000, `radius` = 5.000, `param` = 0, `flags` = 0,
`entries` = '10476,11582,11258', `comment` = 'pull group 16'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 38 AND `kind` = 'pull';
UPDATE `ai_dungeon_step` SET `x` = 257.775, `y` = 118.019, `z` = 110.056,
`comment` = 'pull group 17 approach'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 39 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 276.130, `y` = 122.940, `z` = 109.930, `radius` = 5.000, `param` = 0, `flags` = 0,
`entries` = '11582,10476,11258', `comment` = 'pull group 17'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 40 AND `kind` = 'pull';
UPDATE `ai_dungeon_step` SET `x` = 255.000, `y` = 140.000, `z` = 110.000,
`comment` = 'pull groups 21-23 stand (probed: sees 10477, 10469 and 10498; the old 260.9 130.6 stand had no sight, scholo-sw1 step 38)'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 45 AND `kind` = 'move';
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` BETWEEN 28 AND 40;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) VALUES
('scholomance', 0, 28, 0, 11551, 247.555, 91.343, 110.055, 'pack', ''),
('scholomance', 0, 30, 0, 10476, 277.330, 78.484, 109.982, 'pack', ''),
('scholomance', 0, 30, 1, 11258, 277.681, 80.837, 110.067, 'pack', ''),
('scholomance', 0, 30, 2, 11582, 279.979, 78.909, 109.842, 'pack', ''),
('scholomance', 0, 32, 0, 11258, 246.487, 80.575, 110.173, 'pack', ''),
('scholomance', 0, 32, 1, 11582, 243.487, 80.575, 110.055, 'pack', ''),
('scholomance', 0, 32, 2, 10476, 243.871, 82.969, 109.917, 'pack', ''),
('scholomance', 0, 34, 0, 10489, 281.781, 124.492, 110.040, 'pack', ''),
('scholomance', 0, 36, 0, 11582, 273.496, 102.927, 110.055, 'pack', ''),
('scholomance', 0, 36, 1, 10476, 273.637, 101.085, 110.033, 'pack', ''),
('scholomance', 0, 36, 2, 10476, 276.647, 106.101, 109.758, 'pack', ''),
('scholomance', 0, 36, 3, 11258, 276.349, 101.999, 110.287, 'pack', ''),
('scholomance', 0, 38, 0, 10476, 249.607, 103.293, 110.033, 'pack', ''),
('scholomance', 0, 38, 1, 11582, 249.179, 99.356, 109.806, 'pack', ''),
('scholomance', 0, 38, 2, 11258, 246.482, 100.671, 110.277, 'pack', ''),
('scholomance', 0, 38, 3, 10476, 243.635, 101.195, 109.883, 'pack', ''),
('scholomance', 0, 40, 0, 11582, 275.279, 124.641, 109.842, 'pack', ''),
('scholomance', 0, 40, 1, 10476, 279.041, 124.330, 109.775, 'pack', ''),
('scholomance', 0, 40, 2, 10476, 273.738, 120.894, 109.849, 'pack', ''),
('scholomance', 0, 40, 3, 11258, 276.451, 121.880, 110.252, 'pack', '');
COMMIT;
