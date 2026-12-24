-- scholomance: map 289, 11 legs, 846 steps, 159 pull groups, 383 unit rows
-- Scholomance leg 5 (TBF #1265): the hatchery is no longer fought. Leg 5 seq 0-13 (up to the pull of group 8) stay. The old
-- rows that fight in the hatchery and walk through it (seq 14-34: five hatchery pulls with their rests and stand moves, and the
-- approach path to the stair landing; 21 step rows and 27 unit rows) go. In their place the party rests at the east end, walks
-- to the exact start point 163 154 109.47 and SNEAKS (step kind 'sneak': everybody drinks the item 9172, Invisibility Potion,
-- and walks to the end point 70.133 158.933 103.406 on the stair landing; entries = the hatchery creatures 10678 and 11257 the
-- row is about). The rest at 69.867 173.6 and everything after it to Rattlegore follow unchanged, shifted down by 18 (steps and
-- unit rows, old seq 35-55 -> 17-37). After Rattlegore two rows lead back: a move to the landing (exact) and a sneak back to
-- 163 154 109.47, the start point of the sneak in; leg 6 seq 0 (171.38 136.536 109.638, a plain move, 19 yd on the same floor)
-- walks on from there. Leg 5: 56 -> 40 rows (seq 0-39).
-- The way itself is PROVEN BY HAND on core 0.1.43: five bots drank the potion and walked in one order from 163 154 109.47 to the
-- landing, twice there and once back, no creature engaged, and 60 s on the landing without a potion were quiet. These ROWS are
-- NOT WORKED LIVE yet: the run code for the step kind 'sneak' is a separate branch and these rows need it (an older core refuses the
-- row, so they land together).
-- Counts: 862 -> 846 steps (-21, +5), 164 -> 159 pull groups, 405 -> 383 unit rows. Nothing else in the plan moves: the
-- hatchery creatures are named by no row outside leg 5 seq 14-34.
-- Guards carry seq, kind, entry, coordinates, radius, item, param, flags, timeout_s and entries (ABS(col - v) < 0.05, never = on
-- FLOAT); a second run matches nothing and the insert is ON DUPLICATE KEY UPDATE `seq` = `seq`. One transaction; never edit once
-- applied.
START TRANSACTION;
-- unit rows of the hatchery fights (leg 5 seq 16-28) go
DELETE FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 28 AND `idx` = 6 AND `entry` = 10678 AND ABS(`x` - (106.696)) < 0.05 AND ABS(`y` - (161.245)) < 0.05 AND ABS(`z` - (109.571)) < 0.05 AND `role` = 'pack';
DELETE FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 28 AND `idx` = 5 AND `entry` = 10678 AND ABS(`x` - (122.315)) < 0.05 AND ABS(`y` - (173.168)) < 0.05 AND ABS(`z` - (109.598)) < 0.05 AND `role` = 'pack';
DELETE FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 28 AND `idx` = 4 AND `entry` = 10678 AND ABS(`x` - (109.611)) < 0.05 AND ABS(`y` - (184.281)) < 0.05 AND ABS(`z` - (109.498)) < 0.05 AND `role` = 'pack';
DELETE FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 28 AND `idx` = 3 AND `entry` = 11257 AND ABS(`x` - (111.953)) < 0.05 AND ABS(`y` - (177.731)) < 0.05 AND ABS(`z` - (109.599)) < 0.05 AND `role` = 'pack';
DELETE FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 28 AND `idx` = 2 AND `entry` = 10678 AND ABS(`x` - (112.277)) < 0.05 AND ABS(`y` - (168.629)) < 0.05 AND ABS(`z` - (109.522)) < 0.05 AND `role` = 'pack';
DELETE FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 28 AND `idx` = 1 AND `entry` = 10678 AND ABS(`x` - (121.602)) < 0.05 AND ABS(`y` - (174.446)) < 0.05 AND ABS(`z` - (109.522)) < 0.05 AND `role` = 'pack';
DELETE FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 28 AND `idx` = 0 AND `entry` = 10678 AND ABS(`x` - (107.526)) < 0.05 AND ABS(`y` - (176.268)) < 0.05 AND ABS(`z` - (109.557)) < 0.05 AND `role` = 'pack';
DELETE FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 25 AND `idx` = 4 AND `entry` = 11257 AND ABS(`x` - (112.923)) < 0.05 AND ABS(`y` - (153.844)) < 0.05 AND ABS(`z` - (109.529)) < 0.05 AND `role` = 'pack';
DELETE FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 25 AND `idx` = 3 AND `entry` = 10678 AND ABS(`x` - (114.498)) < 0.05 AND ABS(`y` - (148.609)) < 0.05 AND ABS(`z` - (109.600)) < 0.05 AND `role` = 'pack';
DELETE FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 25 AND `idx` = 2 AND `entry` = 10678 AND ABS(`x` - (118.005)) < 0.05 AND ABS(`y` - (164.643)) < 0.05 AND ABS(`z` - (109.602)) < 0.05 AND `role` = 'pack';
DELETE FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 25 AND `idx` = 1 AND `entry` = 10678 AND ABS(`x` - (120.648)) < 0.05 AND ABS(`y` - (156.756)) < 0.05 AND ABS(`z` - (109.517)) < 0.05 AND `role` = 'pack';
DELETE FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 25 AND `idx` = 0 AND `entry` = 10678 AND ABS(`x` - (122.632)) < 0.05 AND ABS(`y` - (153.995)) < 0.05 AND ABS(`z` - (109.608)) < 0.05 AND `role` = 'pack';
DELETE FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 22 AND `idx` = 4 AND `entry` = 10678 AND ABS(`x` - (130.652)) < 0.05 AND ABS(`y` - (149.997)) < 0.05 AND ABS(`z` - (109.623)) < 0.05 AND `role` = 'pack';
DELETE FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 22 AND `idx` = 3 AND `entry` = 10678 AND ABS(`x` - (129.969)) < 0.05 AND ABS(`y` - (160.768)) < 0.05 AND ABS(`z` - (109.626)) < 0.05 AND `role` = 'pack';
DELETE FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 22 AND `idx` = 2 AND `entry` = 11257 AND ABS(`x` - (130.098)) < 0.05 AND ABS(`y` - (167.375)) < 0.05 AND ABS(`z` - (109.619)) < 0.05 AND `role` = 'pack';
DELETE FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 22 AND `idx` = 1 AND `entry` = 10678 AND ABS(`x` - (134.620)) < 0.05 AND ABS(`y` - (170.416)) < 0.05 AND ABS(`z` - (109.561)) < 0.05 AND `role` = 'pack';
DELETE FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 22 AND `idx` = 0 AND `entry` = 10678 AND ABS(`x` - (137.731)) < 0.05 AND ABS(`y` - (166.521)) < 0.05 AND ABS(`z` - (109.659)) < 0.05 AND `role` = 'pack';
DELETE FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 19 AND `idx` = 2 AND `entry` = 11257 AND ABS(`x` - (145.748)) < 0.05 AND ABS(`y` - (178.377)) < 0.05 AND ABS(`z` - (109.674)) < 0.05 AND `role` = 'pack';
DELETE FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 19 AND `idx` = 1 AND `entry` = 10678 AND ABS(`x` - (142.782)) < 0.05 AND ABS(`y` - (183.829)) < 0.05 AND ABS(`z` - (109.688)) < 0.05 AND `role` = 'pack';
DELETE FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 19 AND `idx` = 0 AND `entry` = 10678 AND ABS(`x` - (150.568)) < 0.05 AND ABS(`y` - (182.894)) < 0.05 AND ABS(`z` - (109.683)) < 0.05 AND `role` = 'pack';
DELETE FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 16 AND `idx` = 1 AND `entry` = 10678 AND ABS(`x` - (142.354)) < 0.05 AND ABS(`y` - (169.091)) < 0.05 AND ABS(`z` - (109.678)) < 0.05 AND `role` = 'pack';
DELETE FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 16 AND `idx` = 0 AND `entry` = 10678 AND ABS(`x` - (151.169)) < 0.05 AND ABS(`y` - (174.608)) < 0.05 AND ABS(`z` - (109.679)) < 0.05 AND `role` = 'pack';
-- the hatchery fights and the walk through it (leg 5 seq 14-34, 21 rows) go
DELETE FROM `ai_dungeon_step`
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 34 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (67.467)) < 0.05 AND ABS(`y` - (170.667)) < 0.05 AND ABS(`z` - (103.406)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '';
DELETE FROM `ai_dungeon_step`
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 33 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (67.200)) < 0.05 AND ABS(`y` - (162.133)) < 0.05 AND ABS(`z` - (103.406)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '';
DELETE FROM `ai_dungeon_step`
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 32 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (70.133)) < 0.05 AND ABS(`y` - (158.933)) < 0.05 AND ABS(`z` - (103.406)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '';
DELETE FROM `ai_dungeon_step`
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 31 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (93.333)) < 0.05 AND ABS(`y` - (154.933)) < 0.05 AND ABS(`z` - (109.539)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '';
DELETE FROM `ai_dungeon_step`
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 30 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (95.733)) < 0.05 AND ABS(`y` - (154.933)) < 0.05 AND ABS(`z` - (109.539)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '';
DELETE FROM `ai_dungeon_step`
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 29 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (98.400)) < 0.05 AND ABS(`y` - (157.333)) < 0.05 AND ABS(`z` - (109.539)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '';
DELETE FROM `ai_dungeon_step`
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 28 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (113.140)) < 0.05 AND ABS(`y` - (173.681)) < 0.05 AND ABS(`z` - (109.552)) < 0.05 AND ABS(`radius` - 14.500) < 0.05 AND `item` = 0 AND `param` = 12 AND `flags` = 83894400 AND `timeout_s` = 0 AND `entries` = '10678,11257';
DELETE FROM `ai_dungeon_step`
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 27 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (122.000)) < 0.05 AND ABS(`y` - (161.000)) < 0.05 AND ABS(`z` - (109.530)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 64 AND `timeout_s` = 0 AND `entries` = '';
DELETE FROM `ai_dungeon_step`
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 26 AND `kind` = 'rest' AND `entry` = 0 AND ABS(`x` - (145.000)) < 0.05 AND ABS(`y` - (158.000)) < 0.05 AND ABS(`z` - (109.609)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 1048576 AND `timeout_s` = 0 AND `entries` = '';
DELETE FROM `ai_dungeon_step`
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 25 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (117.741)) < 0.05 AND ABS(`y` - (155.569)) < 0.05 AND ABS(`z` - (109.571)) < 0.05 AND ABS(`radius` - 9.600) < 0.05 AND `item` = 0 AND `param` = 12 AND `flags` = 83894400 AND `timeout_s` = 0 AND `entries` = '10678,11257';
DELETE FROM `ai_dungeon_step`
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 24 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (134.000)) < 0.05 AND ABS(`y` - (148.000)) < 0.05 AND ABS(`z` - (109.536)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 64 AND `timeout_s` = 0 AND `entries` = '';
DELETE FROM `ai_dungeon_step`
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 23 AND `kind` = 'rest' AND `entry` = 0 AND ABS(`x` - (155.000)) < 0.05 AND ABS(`y` - (155.000)) < 0.05 AND ABS(`z` - (109.519)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 1048576 AND `timeout_s` = 0 AND `entries` = '';
DELETE FROM `ai_dungeon_step`
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 22 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (132.614)) < 0.05 AND ABS(`y` - (163.015)) < 0.05 AND ABS(`z` - (109.618)) < 0.05 AND ABS(`radius` - 13.700) < 0.05 AND `item` = 0 AND `param` = 12 AND `flags` = 83894400 AND `timeout_s` = 0 AND `entries` = '10678,11257';
DELETE FROM `ai_dungeon_step`
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 21 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (152.000)) < 0.05 AND ABS(`y` - (163.000)) < 0.05 AND ABS(`z` - (109.551)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 64 AND `timeout_s` = 0 AND `entries` = '';
DELETE FROM `ai_dungeon_step`
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 20 AND `kind` = 'rest' AND `entry` = 0 AND ABS(`x` - (178.000)) < 0.05 AND ABS(`y` - (158.000)) < 0.05 AND ABS(`z` - (109.600)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 1048576 AND `timeout_s` = 0 AND `entries` = '';
DELETE FROM `ai_dungeon_step`
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 19 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (146.366)) < 0.05 AND ABS(`y` - (181.700)) < 0.05 AND ABS(`z` - (109.682)) < 0.05 AND ABS(`radius` - 4.900) < 0.05 AND `item` = 0 AND `param` = 12 AND `flags` = 83894400 AND `timeout_s` = 0 AND `entries` = '10678,11257';
DELETE FROM `ai_dungeon_step`
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 18 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (163.000)) < 0.05 AND ABS(`y` - (172.000)) < 0.05 AND ABS(`z` - (109.460)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 64 AND `timeout_s` = 0 AND `entries` = '';
DELETE FROM `ai_dungeon_step`
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 17 AND `kind` = 'rest' AND `entry` = 0 AND ABS(`x` - (178.000)) < 0.05 AND ABS(`y` - (158.000)) < 0.05 AND ABS(`z` - (109.600)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 1048576 AND `timeout_s` = 0 AND `entries` = '';
DELETE FROM `ai_dungeon_step`
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 16 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (146.762)) < 0.05 AND ABS(`y` - (171.850)) < 0.05 AND ABS(`z` - (109.678)) < 0.05 AND ABS(`radius` - 5.700) < 0.05 AND `item` = 0 AND `param` = 12 AND `flags` = 83894400 AND `timeout_s` = 0 AND `entries` = '10678';
DELETE FROM `ai_dungeon_step`
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 15 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (163.000)) < 0.05 AND ABS(`y` - (154.000)) < 0.05 AND ABS(`z` - (109.467)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 64 AND `timeout_s` = 0 AND `entries` = '';
DELETE FROM `ai_dungeon_step`
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 14 AND `kind` = 'rest' AND `entry` = 0 AND ABS(`x` - (190.000)) < 0.05 AND ABS(`y` - (165.000)) < 0.05 AND ABS(`z` - (109.787)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 1048576 AND `timeout_s` = 0 AND `entries` = '';
-- the rows from the construct rest (seq 35) to Rattlegore (seq 55) move down by 18, lowest first (unit rows first)
UPDATE `ai_dungeon_step_unit` SET `seq` = 19
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 37 AND `idx` = 0 AND `entry` = 10488 AND ABS(`x` - (107.068)) < 0.05 AND ABS(`y` - (190.099)) < 0.05 AND ABS(`z` - (93.108)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 22
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 40 AND `idx` = 0 AND `entry` = 10488 AND ABS(`x` - (120.187)) < 0.05 AND ABS(`y` - (186.601)) < 0.05 AND ABS(`z` - (93.048)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 25
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 43 AND `idx` = 0 AND `entry` = 10488 AND ABS(`x` - (119.188)) < 0.05 AND ABS(`y` - (176.658)) < 0.05 AND ABS(`z` - (92.726)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 28
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 46 AND `idx` = 0 AND `entry` = 10488 AND ABS(`x` - (118.031)) < 0.05 AND ABS(`y` - (157.799)) < 0.05 AND ABS(`z` - (92.048)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 31
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 49 AND `idx` = 0 AND `entry` = 10488 AND ABS(`x` - (111.355)) < 0.05 AND ABS(`y` - (148.303)) < 0.05 AND ABS(`z` - (92.776)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 34
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 52 AND `idx` = 0 AND `entry` = 10488 AND ABS(`x` - (137.789)) < 0.05 AND ABS(`y` - (154.545)) < 0.05 AND ABS(`z` - (92.255)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 37
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 55 AND `idx` = 0 AND `entry` = 11622 AND ABS(`x` - (137.145)) < 0.05 AND ABS(`y` - (171.676)) < 0.05 AND ABS(`z` - (95.966)) < 0.05 AND `role` = 'boss';
UPDATE `ai_dungeon_step` SET `seq` = 17
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 35 AND `kind` = 'rest' AND `entry` = 0 AND ABS(`x` - (69.867)) < 0.05 AND ABS(`y` - (173.600)) < 0.05 AND ABS(`z` - (103.406)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 1048576 AND `timeout_s` = 0 AND `entries` = '';
UPDATE `ai_dungeon_step` SET `seq` = 18
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 36 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (90.000)) < 0.05 AND ABS(`y` - (178.000)) < 0.05 AND ABS(`z` - (93.600)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 64 AND `timeout_s` = 0 AND `entries` = '';
UPDATE `ai_dungeon_step` SET `seq` = 19
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 37 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (107.068)) < 0.05 AND ABS(`y` - (190.099)) < 0.05 AND ABS(`z` - (93.108)) < 0.05 AND ABS(`radius` - 3.000) < 0.05 AND `item` = 0 AND `param` = 10 AND `flags` = 83894400 AND `timeout_s` = 0 AND `entries` = '10488';
UPDATE `ai_dungeon_step` SET `seq` = 20
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 38 AND `kind` = 'rest' AND `entry` = 0 AND ABS(`x` - (86.000)) < 0.05 AND ABS(`y` - (176.000)) < 0.05 AND ABS(`z` - (94.154)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 1048576 AND `timeout_s` = 0 AND `entries` = '';
UPDATE `ai_dungeon_step` SET `seq` = 21
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 39 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (97.000)) < 0.05 AND ABS(`y` - (182.000)) < 0.05 AND ABS(`z` - (93.085)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 64 AND `timeout_s` = 0 AND `entries` = '';
UPDATE `ai_dungeon_step` SET `seq` = 22
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 40 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (120.187)) < 0.05 AND ABS(`y` - (186.601)) < 0.05 AND ABS(`z` - (93.048)) < 0.05 AND ABS(`radius` - 3.000) < 0.05 AND `item` = 0 AND `param` = 12 AND `flags` = 83894400 AND `timeout_s` = 0 AND `entries` = '10488';
UPDATE `ai_dungeon_step` SET `seq` = 23
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 41 AND `kind` = 'rest' AND `entry` = 0 AND ABS(`x` - (86.000)) < 0.05 AND ABS(`y` - (176.000)) < 0.05 AND ABS(`z` - (94.154)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 1048576 AND `timeout_s` = 0 AND `entries` = '';
UPDATE `ai_dungeon_step` SET `seq` = 24
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 42 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (95.000)) < 0.05 AND ABS(`y` - (181.000)) < 0.05 AND ABS(`z` - (93.085)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 64 AND `timeout_s` = 0 AND `entries` = '';
UPDATE `ai_dungeon_step` SET `seq` = 25
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 43 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (119.188)) < 0.05 AND ABS(`y` - (176.658)) < 0.05 AND ABS(`z` - (92.726)) < 0.05 AND ABS(`radius` - 3.000) < 0.05 AND `item` = 0 AND `param` = 10 AND `flags` = 83894400 AND `timeout_s` = 0 AND `entries` = '10488';
UPDATE `ai_dungeon_step` SET `seq` = 26
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 44 AND `kind` = 'rest' AND `entry` = 0 AND ABS(`x` - (86.000)) < 0.05 AND ABS(`y` - (176.000)) < 0.05 AND ABS(`z` - (94.154)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 1048576 AND `timeout_s` = 0 AND `entries` = '';
UPDATE `ai_dungeon_step` SET `seq` = 27
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 45 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (95.000)) < 0.05 AND ABS(`y` - (181.000)) < 0.05 AND ABS(`z` - (93.085)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 64 AND `timeout_s` = 0 AND `entries` = '';
UPDATE `ai_dungeon_step` SET `seq` = 28
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 46 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (118.031)) < 0.05 AND ABS(`y` - (157.799)) < 0.05 AND ABS(`z` - (92.048)) < 0.05 AND ABS(`radius` - 3.000) < 0.05 AND `item` = 0 AND `param` = 10 AND `flags` = 83894400 AND `timeout_s` = 0 AND `entries` = '10488';
UPDATE `ai_dungeon_step` SET `seq` = 29
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 47 AND `kind` = 'rest' AND `entry` = 0 AND ABS(`x` - (97.000)) < 0.05 AND ABS(`y` - (178.000)) < 0.05 AND ABS(`z` - (93.085)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 1048576 AND `timeout_s` = 0 AND `entries` = '';
UPDATE `ai_dungeon_step` SET `seq` = 30
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 48 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (112.000)) < 0.05 AND ABS(`y` - (171.000)) < 0.05 AND ABS(`z` - (91.946)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 64 AND `timeout_s` = 0 AND `entries` = '';
UPDATE `ai_dungeon_step` SET `seq` = 31
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 49 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (111.355)) < 0.05 AND ABS(`y` - (148.303)) < 0.05 AND ABS(`z` - (92.776)) < 0.05 AND ABS(`radius` - 3.000) < 0.05 AND `item` = 0 AND `param` = 10 AND `flags` = 83894400 AND `timeout_s` = 0 AND `entries` = '10488';
UPDATE `ai_dungeon_step` SET `seq` = 32
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 50 AND `kind` = 'rest' AND `entry` = 0 AND ABS(`x` - (104.000)) < 0.05 AND ABS(`y` - (174.000)) < 0.05 AND ABS(`z` - (93.085)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 1048576 AND `timeout_s` = 0 AND `entries` = '';
UPDATE `ai_dungeon_step` SET `seq` = 33
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 51 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (103.000)) < 0.05 AND ABS(`y` - (157.000)) < 0.05 AND ABS(`z` - (93.085)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 64 AND `timeout_s` = 0 AND `entries` = '';
UPDATE `ai_dungeon_step` SET `seq` = 34
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 52 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (137.789)) < 0.05 AND ABS(`y` - (154.545)) < 0.05 AND ABS(`z` - (92.255)) < 0.05 AND ABS(`radius` - 3.000) < 0.05 AND `item` = 0 AND `param` = 10 AND `flags` = 83894400 AND `timeout_s` = 0 AND `entries` = '10488';
UPDATE `ai_dungeon_step` SET `seq` = 35
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 53 AND `kind` = 'rest' AND `entry` = 0 AND ABS(`x` - (97.000)) < 0.05 AND ABS(`y` - (180.000)) < 0.05 AND ABS(`z` - (93.085)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 1048576 AND `timeout_s` = 0 AND `entries` = '';
UPDATE `ai_dungeon_step` SET `seq` = 36
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 54 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (112.000)) < 0.05 AND ABS(`y` - (172.000)) < 0.05 AND ABS(`z` - (91.998)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 64 AND `timeout_s` = 0 AND `entries` = '';
UPDATE `ai_dungeon_step` SET `seq` = 37
  WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 55 AND `kind` = 'boss' AND `entry` = 11622 AND ABS(`x` - (137.145)) < 0.05 AND ABS(`y` - (171.676)) < 0.05 AND ABS(`z` - (95.966)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 8192 AND `timeout_s` = 0 AND `entries` = '';
-- the new rows: rest and exact start point, the sneak in, and after Rattlegore the way back (no-op where the key exists)
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`) VALUES
('scholomance', 5, 14, 'rest', 0, 178.000, 158.000, 109.600, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before the sneak past the hatchery'),
('scholomance', 5, 15, 'move', 0, 163.000, 154.000, 109.470, 0.000, 0, 0, 64, 0, '', 'hatchery sneak: start point (exact)'),
('scholomance', 5, 16, 'sneak', 0, 70.133, 158.933, 103.406, 0.000, 9172, 0, 0, 0, '10678,11257', 'sneak past the hatchery to the stair landing: the party drinks Invisibility Potion 9172 and walks; the hatchery is not fought'),
('scholomance', 5, 38, 'move', 0, 70.133, 158.933, 103.406, 0.000, 0, 0, 64, 0, '', 'way back: the stair landing (exact), the start of the sneak back'),
('scholomance', 5, 39, 'sneak', 0, 163.000, 154.000, 109.470, 0.000, 9172, 0, 0, 0, '10678,11257', 'sneak back past the hatchery to its east end; leg 6 walks on from here')
ON DUPLICATE KEY UPDATE `seq` = `seq`;
COMMIT;
