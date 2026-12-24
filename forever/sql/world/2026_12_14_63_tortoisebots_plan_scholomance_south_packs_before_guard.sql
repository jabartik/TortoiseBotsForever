-- scholomance: map 289, 11 legs, 638 steps, 125 pull groups, 363 unit rows
--
-- The scholo-r5a run (level 60) was clean through step 25: the two patrollers 10489, the Necrofiend from the C2 stand,
-- group 12 and group 13, 0 deaths. Step 25 moved to 261.900 86.000 109.971, and step 26's stand pull of the Risen
-- Guard 20048789 (10489, loop 800487890) lost the tank 33 s in, killed by a Scholomance Necrolyte 10476 at
-- 261.7 89.8 110.0; all five were dead within about 60 s, every one to a Necrolyte at 261-268 / 86-93. The pause then
-- refused the return ("the landing of step 24 is held by hostiles (entry 10476 guid 55 at 12.8 yd)") and the resume
-- "would walk into a live pack at 261.9 86.0 110.0 (... entry 10476 guid 50 at 21.2 yd ...)". Stopped.
--
-- From the committed tables (data/plans/spawns-map289.tsv) that stand is 19.1 yd 3D from group 15's Necrolyte
-- 20048974 (273.637 101.085) and 18.4 yd from group 16 (20048970 243.635 101.195; 20091336 249.607 103.293 at
-- 21.2 yd), inside a level 57-60 creature's aggro range for a level-60 party. The tank stood 3.8 yd further north
-- (261.7 89.8, 16.4 yd from 20048974) when he died. The old comment's "18.4 yd or more from groups 15 and 16" was too
-- close: groups 15 and 16 must die before anything stands at 261.900 86.000.
--
-- The rule: a stand pull holds while another formation's patrol is within 30 yd 2D of the line the pull runs from the
-- pack to the stand (kStandPullPathClearYd, runtime/DungeonRunPolicy.h), and the wait ends when the patrol walks off.
-- The Risen Guard's loop nodes are 24.0/27.4/41.3/35.1/14.2/14.2/21.7 yd 2D from group 15's pull line and
-- 42.7/32.2/26.2/13.8/19.3/36.9/41.2 yd from group 16's, so each shot goes while the guard is on the far side of its
-- lap: a bounded wait. Neither pack is pulled while the guard is within the 10 yd call for help (their nearest units
-- are 8.4 / 9.6 yd from the loop).
--
-- Leg 0 seq 33-38 now stands at group 12's dead Necrolyte spawn 277.330 78.484 and pulls group 15 (22.9-27.6 yd,
-- 35.0 yd or more from group 16, 35.3 yd from the guard loop), stands at group 13's dead 11258 spawn 246.487 80.575
-- and pulls group 16 (19.0-22.9 yd, 34.0 yd or more from group 15, 32.5 yd from the loop), then stands at
-- 261.900 86.000 -- now 25.5 yd from the loop and 34.4 yd or more from groups 17 and 19 -- and pulls the Risen Guard.
--
-- Idempotent: UPDATE by (plan, leg, seq, kind) with fixed values and DELETE + INSERT of the unit rows of leg 0 seq
-- 34-38; never edit this file once applied; add a newer migration.

START TRANSACTION;
UPDATE `ai_dungeon_step` SET `x` = 277.330, `y` = 78.484, `z` = 109.982,
`comment` = 'pull group 15 stand (group 12''s dead Necrolyte 20048972 spawn: 22.9-27.6 yd from group 15, 35.0 yd or more from group 16, 35.3 yd from the Risen Guard loop 800487890; scholo-r5a step 26: 261.9 86.0 stood 19.1/18.4 yd from groups 15/16)'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 33 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 275.030, `y` = 103.030, `z` = 110.030, `radius` = 5.000, `param` = 30, `flags` = 8192,
`entries` = '11582,10476,11258',
`comment` = 'pull group 15; stand pull from seq 33 (before the Risen Guard)'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 34 AND `kind` = 'pull';
UPDATE `ai_dungeon_step` SET `x` = 246.487, `y` = 80.575, `z` = 110.173,
`comment` = 'pull group 16 stand (group 13''s dead 11258 20091427 spawn: 19.0-22.9 yd from group 16, 34.0 yd or more from group 15, 32.5 yd from the Risen Guard loop)'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 35 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 247.230, `y` = 101.130, `z` = 110.000, `radius` = 5.000, `param` = 30, `flags` = 8192,
`entries` = '10476,11582,11258',
`comment` = 'pull group 16; stand pull from seq 35'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 36 AND `kind` = 'pull';
UPDATE `ai_dungeon_step` SET `x` = 261.900, `y` = 86.000, `z` = 109.971,
`comment` = 'pull group 18 stand (groups 15 and 16 dead: 34.4 yd or more from groups 17 and 19, 25.5 yd from the Risen Guard loop 800487890)'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 37 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 281.940, `y` = 121.340, `z` = 109.970, `radius` = 5.000, `param` = 30, `flags` = 8192,
`entries` = '10489',
`comment` = 'pull group 18, the Risen Guard 20048789 on loop 800487890: stand pull from seq 37 (groups 15 and 16 dead)'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 38 AND `kind` = 'pull';
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` BETWEEN 34 AND 38;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) VALUES
('scholomance', 0, 34, 0, 11582, 273.496, 102.927, 110.055, 'pack', ''),
('scholomance', 0, 34, 1, 10476, 273.637, 101.085, 110.033, 'pack', ''),
('scholomance', 0, 34, 2, 10476, 276.647, 106.101, 109.758, 'pack', ''),
('scholomance', 0, 34, 3, 11258, 276.349, 101.999, 110.287, 'pack', ''),
('scholomance', 0, 36, 0, 10476, 249.607, 103.293, 110.033, 'pack', ''),
('scholomance', 0, 36, 1, 11582, 249.179, 99.356, 109.806, 'pack', ''),
('scholomance', 0, 36, 2, 11258, 246.482, 100.671, 110.277, 'pack', ''),
('scholomance', 0, 36, 3, 10476, 243.635, 101.195, 109.883, 'pack', ''),
('scholomance', 0, 38, 0, 10489, 281.781, 124.492, 110.040, 'pack', '');
COMMIT;
