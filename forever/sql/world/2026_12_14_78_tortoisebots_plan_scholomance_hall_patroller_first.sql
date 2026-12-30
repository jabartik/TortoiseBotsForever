-- scholomance: map 289, 11 legs, 640 steps, 126 pull groups, 363 unit rows
--
-- The scholo-r6a run (level 60, from step 16) was clean through step 37: groups 15 and 16 from the dead group 12/13
-- spawns, the Risen Guard, groups 17, 19 and 20. Step 38 (leg 0 seq 46, groups 21-23 from the 255.000 140.000 stand)
-- lost the tank to a Risen Protector 10487 at 252-258 / 137-150 and wiped; a back-off paused the run at step 29, and the
-- retry lost the tank to a Risen Protector again. That Protector is the hall patroller 20048781 on lane 800487810
-- (170.7-255.2 x, y 153-155): its east node 255.193 154.582 is 14.6 yd 2D from the 255.000 140.000 stand and 12.0 yd from
-- the groups 21-23 pull line, and the plan only pulled it at seq 66, far west. The stand pull held until it walked off,
-- shot, and the patroller walked back into the fight. Step 44 (seq 56, group 25 from the 241.211 146.526 approach) then
-- wiped to the Necrofiend 11551 20091327 (loop 800913270, 24.1-24.3 yd from that approach) with the Adepts and a
-- Necromancer; the hall lane passed 12.0 yd from that approach too.
--
-- The rule: a stand pull holds while another formation's patrol is within 30 yd 2D of the line the pull runs from the
-- pack to the stand (kStandPullPathClearYd, runtime/DungeonRunPolicy.h), and the wait ends when the patrol walks off.
--
-- Leg 0 seq 45-48 now pulls the hall patroller FIRST from the probed 255.000 140.000 stand at its east node (in shot,
-- 28.5 yd, for 49.9 yd of each lap; the Necrofiend loop is 35.4 yd or more from that line), then pulls groups 21-23 from
-- the same stand (seq 47-48, the free seqs). Seq 55-56 pull group 25 as a stand pull from group 24's dead Risen Protector
-- 20048963 spawn 259.834 164.623 (15.9-22.8 yd from group 25, 41.3 yd or more from every other live unit; the Necrofiend
-- loop is 23.0 yd or more from the pull line, 37.6 yd or more except its node 219.7 157.4: a bounded wait). Seq 66 keeps
-- the two other hall patrollers 20091332 and 20048784. 2 steps added (1 pull): plan 640 steps, 126 pull groups, 363 unit
-- rows.
--
-- Idempotent: UPDATE by (plan, leg, seq, kind) with fixed values, DELETE + INSERT of the step rows of leg 0 seq 47-48
-- and of the unit rows of leg 0 seq 46-48 and 66; never edit this file once applied; add a newer migration.

START TRANSACTION;
UPDATE `ai_dungeon_step` SET `x` = 255.000, `y` = 140.000, `z` = 110.000,
`comment` = 'pull the hall patroller stand (the probed groups 21-23 stand: lane 800487810''s east node 255.2 154.6 at 14.6 yd, in shot for 49.9 yd of each lap; scholo-r6a step 38: that patroller killed the tank here)'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 45 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 255.193, `y` = 154.582, `z` = 109.749, `radius` = 5.000, `param` = 30, `flags` = 8192,
`entries` = '10487',
`comment` = 'pull the hall patroller 20048781 (10487, lane 800487810) at its east end; stand pull from seq 45 (before groups 21-23)'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 46 AND `kind` = 'pull';
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` BETWEEN 47 AND 48;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`) VALUES
('scholomance', 0, 47, 'move', 0, 255.000, 140.000, 110.000, 0.000, 0, 0, 0, 0, '', 'pull groups 21-23 stand (probed: sees 10477, 10469 and 10498; the hall patroller 20048781 died at seq 46)'),
('scholomance', 0, 48, 'pull', 0, 275.088, 153.447, 109.868, 5.000, 0, 30, 8192, 0, '10477,10469,10498', 'pull groups 21-23 (stand pull from seq 47)');
UPDATE `ai_dungeon_step` SET `x` = 259.834, `y` = 164.623, `z` = 109.848,
`comment` = 'pull group 25 stand (group 24''s dead Risen Protector 20048963 spawn: 15.9-22.8 yd from group 25, 41.3 yd or more from other live units; scholo-r6a step 44: the 241.2 146.5 approach was 24 yd from the Necrofiend loop 800913270)'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 55 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 241.210, `y` = 165.530, `z` = 109.740, `radius` = 5.000, `param` = 30, `flags` = 8192,
`entries` = '10477,10469',
`comment` = 'pull group 25; stand pull from seq 55'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 56 AND `kind` = 'pull';
UPDATE `ai_dungeon_step` SET
`comment` = 'pull the hall patrollers 20091332, 20048784 (lanes 800913320, 800487840; 20048781 died at seq 46); stand pull from seq 65'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 66 AND `kind` = 'pull';
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` BETWEEN 46 AND 48;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 66;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) VALUES
('scholomance', 0, 46, 0, 10487, 177.948, 152.809, 109.523, 'pack', ''),
('scholomance', 0, 48, 0, 10477, 276.195, 150.866, 109.868, 'pack', ''),
('scholomance', 0, 48, 1, 10469, 272.357, 155.600, 109.865, 'pack', ''),
('scholomance', 0, 48, 2, 10498, 276.712, 153.875, 109.869, 'pack', ''),
('scholomance', 0, 66, 0, 10487, 198.665, 172.760, 109.879, 'pack', ''),
('scholomance', 0, 66, 1, 10469, 183.616, 150.862, 109.618, 'pack', '');
COMMIT;
