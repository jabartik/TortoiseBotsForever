-- scholomance: map 289, 11 legs, 623 steps, 124 pull groups, 356 unit rows
--
-- Live run scholo-full6-0435 (level 60, AutoCc=0 StandPullPreCc=0 StallGuards=1) wiped three times at steps 17/18: the
-- seq 25 approach stood on two Risen Guard lanes, group 11's own 800913390 (nodes 253.0 75.7 / 267.5 75.3) and the
-- north-south patrol 800489750 of the Risen Guard spawn 20048975 that only leg 0 seq 44 owned, whose lane runs through
-- the middle of the room from 260.9 130.3 to 261.8 69.6; the Risen Guards 10489, Necrolytes 10476, Necrofiend 11551 and
-- Risen Lackey 10482 killed the party around 250-261 84-116 and the run stopped at 16 deaths. The seq 25 move goes into
-- the room's south doorway (261.000 62.000 109.960), 2.7 yd from the point the party reached and 14.8 / 7.6 yd flat from
-- the two lanes, 29.6 yd flat from the Necrofiend lane 800487940, and 23.1 yd 3D or more from every other creature on
-- its floor (10476 20048972 23.2, 11258 20091427 23.6; Jandice 10503 at 19.6 is 14 yd below). The seq 26 pull becomes a
-- stand pull of group 11 and that lane guard: the guard's spawn is a second unit row, so leg 0 seq 44 keeps its own row
-- for the guard met still alive. Seq 24 and seq 44 keep their values and the step count stays 623.
--
-- Idempotent: keyed by (plan, leg, seq); never edit this file once applied; add a newer migration.

START TRANSACTION;
UPDATE `ai_dungeon_step` SET `x` = 261.000, `y` = 62.000, `z` = 109.960,
`comment` = 'pull group 11 stand (in the south doorway, off the room)'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 25 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `flags` = 8192, `param` = 30, `entries` = '10489',
`comment` = 'pull group 11 with the room''s north-south lane guard 20048975 (lanes 800913390, 800489750); stand pull from seq 25'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 26 AND `kind` = 'pull';
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 26 AND `idx` >= 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) VALUES
('scholomance', 0, 26, 1, 10489, 260.888, 130.607, 110.057, 'pack', '');
COMMIT;
