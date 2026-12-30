-- TortoiseBotsForever: two finished dungeon plans after their regression runs on core 0.1.43 (#1265)
-- blackmaw_hold: kill_first gets Withermaw Alpha (247195). zulfarrak: the pulls of steps 26 and 105 become stand pulls,
-- exactly the rows as played; 287 steps, 133 unit rows.
--
-- PROVEN (live segment, not a full run): Blackmaw Hold steps 139-148, two of two tries, no death, the skull on Withermaw,
-- dead after 73 s and 42 s.
-- PROVEN (live segments, two tries each): both new stands. No death at steps 26 or 105 and the old chase did not happen.
-- One unit of a later row comes along on its own every time, spawn 20044177 (row of step 29) at step 26 and spawn
-- 20081578 (row of step 106) at step 105. Both stay in their old rows: a later row whose unit is already dead passes.
-- NOT PROVEN: a full run of either plan with these rows. The camp no row owns beside leg 9 (20081590, 20081592,
-- 20081594, 20081595) is not changed here.
-- Guards carry kind, entry, coordinates, radius, flags and entries (ABS(col - v) < 0.05, never = on FLOAT); each
-- Zul'Farrak spot runs only when its old rows are all there, so a second run changes nothing. One transaction; never
-- edit once applied.
START TRANSACTION;
-- Blackmaw Hold: Withermaw Alpha (247195) gets the skull, not only his endless adds
UPDATE `ai_dungeon_plan` SET `kill_first` = '258668,247996,247195'
  WHERE `plan` = 'blackmaw_hold' AND `kill_first` = '258668,247996';
-- Zul'Farrak: every row and unit row below runs only when the old rows of its spot are all there
SET @a := (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'zulfarrak' AND `leg` = 3 AND `seq` = 9 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (1643.650)) < 0.05 AND ABS(`y` - (904.000)) < 0.05 AND ABS(`z` - (9.400)) < 0.05 AND ABS(`radius` - 10.000) < 0.05 AND `flags` = 0 AND `entries` = '5648,7247');
SET @c := (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'zulfarrak' AND `leg` = 9 AND `seq` = 3 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (1651.910)) < 0.05 AND ABS(`y` - (1213.230)) < 0.05 AND ABS(`z` - (9.320)) < 0.05 AND ABS(`radius` - 30.000) < 0.05 AND `flags` = 0 AND `entries` = '7246,8095');
SET @d := (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'zulfarrak' AND `leg` = 9 AND `seq` = 4 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (1640.000)) < 0.05 AND ABS(`y` - (1205.000)) < 0.05 AND ABS(`z` - (9.200)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `flags` = 0 AND `entries` = '');
-- step 26: the move before it becomes the stand, the pull a stand pull
UPDATE `ai_dungeon_step` SET `x` = 1627.0, `y` = 887.0, `z` = 8.97, `comment` = 'stand for pull group 5'
  WHERE `plan` = 'zulfarrak' AND `leg` = 3 AND `seq` = 8 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (1620.000)) < 0.05 AND ABS(`y` - (880.000)) < 0.05 AND ABS(`z` - (8.970)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `flags` = 8192, `comment` = 'pull group 5, stand pull from seq 8'
  WHERE `plan` = 'zulfarrak' AND `leg` = 3 AND `seq` = 9 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (1643.650)) < 0.05 AND ABS(`y` - (904.000)) < 0.05 AND ABS(`z` - (9.400)) < 0.05 AND ABS(`radius` - 10.000) < 0.05 AND `flags` = 0 AND `entries` = '5648,7247' AND @a = 1;
-- step 105: the old pull row becomes the stand, the old approach move the stand pull, the unit rows follow
UPDATE `ai_dungeon_step_unit` SET `seq` = 4
  WHERE `plan` = 'zulfarrak' AND `leg` = 9 AND `seq` = 3 AND `idx` = 0 AND `entry` = 8095 AND ABS(`x` - (1653.660)) < 0.05 AND ABS(`y` - (1214.470)) < 0.05 AND ABS(`z` - (9.240)) < 0.05 AND `role` = 'patrol' AND @c = 1 AND @d = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 4
  WHERE `plan` = 'zulfarrak' AND `leg` = 9 AND `seq` = 3 AND `idx` = 1 AND `entry` = 7246 AND ABS(`x` - (1649.430)) < 0.05 AND ABS(`y` - (1214.940)) < 0.05 AND ABS(`z` - (9.543)) < 0.05 AND `role` = 'pack' AND @c = 1 AND @d = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 4
  WHERE `plan` = 'zulfarrak' AND `leg` = 9 AND `seq` = 3 AND `idx` = 2 AND `entry` = 7246 AND ABS(`x` - (1652.630)) < 0.05 AND ABS(`y` - (1210.280)) < 0.05 AND ABS(`z` - (9.168)) < 0.05 AND `role` = 'pack' AND @c = 1 AND @d = 1;
UPDATE `ai_dungeon_step` SET `kind` = 'move', `x` = 1636.0, `y` = 1193.0, `z` = 9.2, `radius` = 0, `entries` = '', `comment` = 'stand for pull group 2'
  WHERE `plan` = 'zulfarrak' AND `leg` = 9 AND `seq` = 3 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (1651.910)) < 0.05 AND ABS(`y` - (1213.230)) < 0.05 AND ABS(`z` - (9.320)) < 0.05 AND ABS(`radius` - 30.000) < 0.05 AND `flags` = 0 AND `entries` = '7246,8095' AND @c = 1 AND @d = 1;
UPDATE `ai_dungeon_step` SET `kind` = 'pull', `x` = 1651.91, `y` = 1213.23, `z` = 9.32, `radius` = 15, `flags` = 8192, `entries` = '7246,8095', `comment` = 'pull group 2, stand pull from seq 3'
  WHERE `plan` = 'zulfarrak' AND `leg` = 9 AND `seq` = 4 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (1640.000)) < 0.05 AND ABS(`y` - (1205.000)) < 0.05 AND ABS(`z` - (9.200)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `flags` = 0 AND `entries` = '' AND @c = 1 AND @d = 1;
COMMIT;
