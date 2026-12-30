-- scholomance: map 289, 11 legs, 815 steps, 169 pull groups, 416 unit rows
-- Scholomance leg 0 (TBF #1265, full run 7, 2026-12-21): step 13, the groups 8 + 9 stand pull of 10471/10470 paused 203 s
-- because the lap guard 10489 20091339 (lane 800913390) stayed within 30 yd of the pull way. The lap guard already has
-- its own stand pull (2026_12_20_25, moved to seq 23); it now goes before groups 8 + 9 as well, from the same floor
-- stand 261.79 69.58: after the seq 11 rest, seq 12 moves to that stand, seq 13 stand-pulls 10489 alone at 260.0 75.5
-- (param 12, stand pull + no walk), seq 14 waits, seq 15 rests, seq 16 moves to the groups 8 + 9 stand 235.5 54.0 and
-- seq 17 pulls 10471,10470; old seq 15-22 sit +4 at 19-26, the old lap guard block seq 23-26 is gone and group 12
-- stays at seq 27. DESIGN, NOT LIVE-PROVED. One transaction: leg 0 seq 12-26 unit rows then step rows replaced by
-- DELETE + INSERT (8 unit rows, 15 step rows); counts stay 815 / 169 / 416. Never edit once applied; add a newer migration.
START TRANSACTION;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` BETWEEN 12 AND 26;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` BETWEEN 12 AND 26;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`) VALUES
('scholomance', 0, 12, 'move', 0, 261.790, 69.580, 109.973, 0.000, 0, 0, 0, 0, '', 'pull the lap guard 10489 stand before groups 8 + 9 (malicia full run 1a fix2: tb los from here sees 10476/11258/11582 at 17.9/19.5/20.4 yd; the old seq 23 own pull moved ahead of step 13)'),
('scholomance', 0, 13, 'pull', 0, 260.000, 75.500, 109.972, 5.000, 0, 12, 16785408, 0, '10489', 'pull the lap guard 20091339 (lane 800913390) alone before groups 8 + 9: its loop stays within 30 yd of the step-13 way; stand pull from seq 12 (lane 6 yd off the stand), no walk (was seq 23)'),
('scholomance', 0, 14, 'wait_clear', 0, 261.790, 69.580, 109.973, 5.000, 0, 0, 0, 300, '', 'wait for the lap guard 20091339 (125 yd lap): it holds the wait until it dies and is pulled when it comes back in shot; up to 300 s'),
('scholomance', 0, 15, 'rest', 0, 261.000, 67.000, 110.000, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before groups 8 + 9 (the lap guard is dead)'),
('scholomance', 0, 16, 'move', 0, 235.500, 54.000, 115.791, 0.000, 0, 0, 0, 0, '', 'pull groups 8 + 9 stand (the trio of the lane patroller 20300839 23.0-29.0 yd off; group 10 34.4-36.7 yd, out of shot); after the lap guard pull'),
('scholomance', 0, 17, 'pull', 0, 240.164, 28.856, 115.778, 5.000, 0, 30, 16785408, 0, '10471,10470', 'pull groups 8 + 9: the lane patroller 20300839 at its spawn and its trio (group 10 13.0 yd off is left for seq 24); stand pull from seq 16, no walk'),
('scholomance', 0, 18, 'rest', 0, 235.500, 54.000, 115.791, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before the Risen Guard walker'),
('scholomance', 0, 19, 'move', 0, 231.200, 43.200, 115.756, 0.000, 0, 0, 0, 0, '', 'pull the Risen Guard walker stand (the group 10 stand: lane 800488460 passes 11.2 yd off, 37.5 yd of it in shot; group 10 23.3 yd off)'),
('scholomance', 0, 20, 'pull', 0, 223.939, 34.625, 115.712, 5.000, 0, 30, 16785408, 0, '10489', 'pull the Risen Guard walker 20048846 alone (its lane passes 8.3 yd from group 10; scholo-r10a met it in the step 18 wipe); stand pull from seq 19, no walk'),
('scholomance', 0, 21, 'wait_clear', 0, 231.200, 43.200, 115.756, 5.000, 0, 0, 0, 300, '', 'wait for the Risen Guard walker 20048846 (163 yd lap): it holds the wait until it dies and is pulled when it comes back in shot; up to 300 s'),
('scholomance', 0, 22, 'rest', 0, 231.200, 43.200, 115.756, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before group 10'),
('scholomance', 0, 23, 'move', 0, 231.200, 43.200, 115.756, 0.000, 0, 0, 0, 0, '', 'pull group 10 stand (23.3-25.4 yd, in shot; 37.7 yd or more from the south room packs, 43.7 yd from the Blood Steward lane 800913740)'),
('scholomance', 0, 24, 'pull', 0, 230.142, 18.866, 115.809, 3.000, 0, 30, 16785408, 0, '10471,10470', 'pull group 10 (20048841, 20048848) alone: the fight stays at the stand, off the south room packs (17.6 yd from the pair); stand pull from seq 23, no walk'),
('scholomance', 0, 25, 'rest', 0, 231.200, 43.200, 115.756, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before group 12'),
('scholomance', 0, 26, 'move', 0, 261.790, 69.580, 109.973, 0.000, 0, 0, 0, 0, '', 'pull group 12 stand (malicia full run 1a fix2: tb los from here sees 10476/11258/11582 at 17.9/19.5/20.4 yd; the old 261.0 67.0 left the tank 6 yd south behind a sight edge at y 65.5)');
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) VALUES
('scholomance', 0, 13, 0, 10489, 240.676, 76.300, 110.122, 'pack', ''),
('scholomance', 0, 17, 0, 10471, 238.317, 30.183, 115.717, 'pack', ''),
('scholomance', 0, 17, 1, 10470, 240.293, 27.834, 115.800, 'pack', ''),
('scholomance', 0, 17, 2, 10470, 242.780, 32.143, 115.791, 'pack', ''),
('scholomance', 0, 17, 3, 10471, 239.267, 25.264, 115.805, 'pack', ''),
('scholomance', 0, 20, 0, 10489, 187.713, 34.222, 115.708, 'pack', ''),
('scholomance', 0, 24, 0, 10471, 230.720, 19.919, 115.809, 'pack', ''),
('scholomance', 0, 24, 1, 10470, 229.563, 17.813, 115.808, 'pack', '');
COMMIT;
