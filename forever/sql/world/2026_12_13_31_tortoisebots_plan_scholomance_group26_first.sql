-- scholomance: map 289, 11 legs, 625 steps, 125 pull groups, 363 unit rows
--
-- Live run scholo-sw1-2129 (level 60, StandPullPreCc=0, StallGuards=1, DungeonRunLosPull=1): steps 0-37 clean; at step
-- 38 (leg 0 seq 46) the stand pull of groups 21-23 paused with no line of sight to 10477 (22.4 yd, the tank's first
-- point 12.0 yd off the stand), and the pull went out after a resume with no death.
-- Step 41 (leg 0 seq 53) moved to the group 25 approach 241.211 146.526 109.679, 7.2 yd from one of group 26's units
-- and 10.5 / 10.5 / 12.8 yd from its other three, so the arrival started the group 26 fight two rows early (groups 26
-- and 27-29, the Necrofiend 11551): nine member deaths in five minutes, a back-off pause, then a wipe loop of three
-- death rounds (17 deaths, the tank died, stopped).
-- Group 26 is now pulled first, as a stand pull from the group 24 stand (24.8-30.4 yd 3D from its units, 24 yd or more
-- from the units of group 25 and groups 27-29, clear of the Necrofiend lane 800913270), and seq 55 returns to the old
-- group 25 approach only after group 26 is dead.
--
-- Idempotent: UPDATE by (plan, leg, seq, kind) with fixed values and DELETE + INSERT of the two seqs' unit rows; never
-- edit this file once applied; add a newer migration.

START TRANSACTION;
UPDATE `ai_dungeon_step` SET `x` = 260.500, `y` = 140.000, `z` = 109.900,
`comment` = 'pull group 26 stand (the group 24 stand: 24.8-30.4 yd from group 26; the old group 25 approach stood 7.2 yd from group 26, scholo-sw1 step 41)'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 53 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 232.440, `y` = 141.410, `z` = 109.720, `radius` = 5.000, `param` = 30, `flags` = 8192,
`entries` = '10469,10477,10498', `comment` = 'pull group 26; stand pull from seq 53'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 54 AND `kind` = 'pull';
UPDATE `ai_dungeon_step` SET `x` = 241.211, `y` = 146.526, `z` = 109.679,
`comment` = 'pull group 25 approach (group 26 is dead)'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 55 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 241.210, `y` = 165.530, `z` = 109.740, `radius` = 5.000, `param` = 0, `flags` = 0,
`entries` = '10477,10469', `comment` = 'pull group 25'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 56 AND `kind` = 'pull';
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 54;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 56;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) VALUES
('scholomance', 0, 54, 0, 10469, 235.725, 141.804, 109.728, 'pack', ''),
('scholomance', 0, 54, 1, 10477, 232.765, 140.263, 109.724, 'pack', ''),
('scholomance', 0, 54, 2, 10498, 231.218, 143.303, 109.723, 'pack', ''),
('scholomance', 0, 54, 3, 10477, 230.069, 140.256, 109.723, 'pack', ''),
('scholomance', 0, 56, 0, 10477, 243.902, 164.119, 109.742, 'pack', ''),
('scholomance', 0, 56, 1, 10469, 242.655, 165.943, 109.739, 'pack', ''),
('scholomance', 0, 56, 2, 10469, 237.077, 166.516, 109.729, 'pack', '');
COMMIT;
