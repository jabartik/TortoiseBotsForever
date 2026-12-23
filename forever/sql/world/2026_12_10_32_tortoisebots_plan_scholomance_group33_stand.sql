-- scholomance: map 289, 11 legs, 623 steps, 124 pull groups, 355 unit rows
--
-- Both Necrofiend lanes of the lower room run through group 33: lane 800484690 (spawn 20048469) passes 0.4 yd from its
-- units and lane 800914200 (spawn 20091420) does too, and both patrollers were owned only by later rows (leg 0 seq 78,
-- leg 4 seq 42). Live run scholo-full5-0215 took group 33's pack and both Necrofiends together at step 54: 8 members died
-- in 5 minutes, the run paused, resumed into a wipe loop and stopped after 19 deaths. The seq 69 move keeps the stairs top
-- the party already stands on (198.0 118.0 109.2): 14.8-26.3 yd flat from group 33's units, 16.0 and 22.3 yd from the two
-- lanes, and 22 yd 3D or more from every map 289 creature that no earlier pull row owns. The seq 70 pull becomes a stand
-- pull of group 33 and both patrollers; their spawns stay the unit rows of seq 78 and leg 4 seq 42, for a run that meets
-- the patrollers still alive.
--
-- Idempotent: keyed by (plan, leg, seq); never edit this file once applied; add a newer migration.

START TRANSACTION;
UPDATE `ai_dungeon_step` SET `comment` = 'pull group 33 stand'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 69 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `flags` = 8192, `param` = 30, `entries` = '10495,10485,10481,11551',
`comment` = 'pull group 33 with the room''s two Necrofiend patrollers (lanes 800484690, 800914200); stand pull from seq 69'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 70 AND `kind` = 'pull';
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 70 AND `idx` >= 6;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) VALUES
('scholomance', 0, 70, 6, 11551, 209.233, 73.282, 104.798, 'pack', ''),
('scholomance', 0, 70, 7, 11551, 210.082, 82.179, 104.244, 'pack', '');
COMMIT;
