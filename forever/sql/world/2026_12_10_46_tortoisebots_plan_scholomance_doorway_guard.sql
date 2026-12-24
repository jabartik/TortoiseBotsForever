-- scholomance: map 289, 11 legs, 625 steps, 126 pull groups, 363 unit rows
--
-- Live run scholo-seg0-1537 (level 60, AutoCc=0 StandPullPreCc=0 StallGuards=1) was in combat on arrival at the r6
-- doorway stand: 4-8 yd from the south node (261.790 69.580) of the room's north-south Risen Guard lane 800489750, the
-- lane guard 20048975 walked into the party (a mage in combat at 264.2 65.9, no pull event), the fight took three Risen
-- Guards 10489 and a Necrofiend 11551, the tank ran 40 yd north to the guard's spawn and the room's Necrolytes 10476 and
-- Necrofiend 11551 killed the party there: three wipes, 17 deaths, stopped at step 18. The seq 24 move goes to the stairs
-- top (254.933 45.600 117.273), 26.0 yd 3D from the lane's south node and 22 yd 3D or more from every creature no
-- earlier pull row owns; seq 25 becomes a stand pull of the lane guard alone at that node; seq 26 pulls group 11's own
-- Risen Guard 20091339 on lane 800913390, and the lane guard's spawn row goes so only seq 44 owns it.
--
-- Idempotent: keyed by (plan, leg, seq, idx); never edit this file once applied; add a newer migration.

START TRANSACTION;
UPDATE `ai_dungeon_step` SET `x` = 254.933, `y` = 45.600, `z` = 117.273, `radius` = 0, `entries` = '', `param` = 0,
`flags` = 0,
`comment` = 'pull stand for the north-south lane guard: the stairs top, 26 yd from its lane''s south end (scholo-seg0-1537)'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 24 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `kind` = 'pull', `x` = 261.790, `y` = 69.580, `z` = 109.973, `radius` = 5.000,
`entries` = '10489', `param` = 30, `flags` = 8192,
`comment` = 'pull the room''s north-south lane guard 20048975 alone: stand pull from seq 24 (it passes the doorway every lap)'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 25 AND `kind` = 'move';
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 25;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) VALUES
('scholomance', 0, 25, 0, 10489, 260.888, 130.607, 110.057, 'pack', '');
UPDATE `ai_dungeon_step` SET `param` = 0, `flags` = 0,
`comment` = 'pull group 11 (its Risen Guard 20091339 on lane 800913390)'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 26 AND `kind` = 'pull';
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 26 AND `idx` = 1;
COMMIT;
