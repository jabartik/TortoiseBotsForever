-- TortoiseBotsForever: two finished dungeon plans after their regression runs on core 0.1.43 (#1265)
-- blackmaw_hold: kill_first gets Withermaw Alpha (247195). zulfarrak: the pulls of steps 26 and 105 become stand pulls;
-- zulfarrak 287 -> 286 steps (leg 9: 14 -> 13 rows), 133 unit rows unchanged.
--
-- PROVEN (live segment, not a full run): Blackmaw Hold steps 139-148, two of two tries, no death, the skull on Withermaw,
-- dead after 73 s and 42 s.
-- PROVEN (live segments, two tries each): both new stands. No death at steps 26 or 105 and the old chase did not happen;
-- the fights ran with one unit of a later row joining every time, spawn 20044177 at step 26 and spawn 20081578 at step 105.
-- NOT PROVEN: the unit lists with these two units in them (changed after the tries; 20081578's old row is gone). Both
-- units stand beyond the offline range check from their stand (55 yd and 31 yd): a stand pull that had to fetch one of
-- them alone could not reach it from there.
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
SET @b := (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'zulfarrak' AND `leg` = 3 AND `seq` = 12 AND `idx` = 4 AND `entry` = 7246 AND ABS(`x` - (1662.340)) < 0.05 AND ABS(`y` - (929.703)) < 0.05 AND ABS(`z` - (9.127)) < 0.05 AND `role` = 'pack');
SET @c := (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'zulfarrak' AND `leg` = 9 AND `seq` = 3 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (1651.910)) < 0.05 AND ABS(`y` - (1213.230)) < 0.05 AND ABS(`z` - (9.320)) < 0.05 AND ABS(`radius` - 30.000) < 0.05 AND `flags` = 0 AND `entries` = '7246,8095');
SET @d := (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'zulfarrak' AND `leg` = 9 AND `seq` = 5 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (1652.060)) < 0.05 AND ABS(`y` - (1219.910)) < 0.05 AND ABS(`z` - (9.670)) < 0.05 AND ABS(`radius` - 15.000) < 0.05 AND `flags` = 0 AND `entries` = '5649');
-- step 26: the move before it becomes the stand, the pull a stand pull that also owns spawn 20044177 of the row at seq 12
UPDATE `ai_dungeon_step` SET `x` = 1627.0, `y` = 887.0, `z` = 8.97, `comment` = 'stand for pull group 5'
  WHERE `plan` = 'zulfarrak' AND `leg` = 3 AND `seq` = 8 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (1620.000)) < 0.05 AND ABS(`y` - (880.000)) < 0.05 AND ABS(`z` - (8.970)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1 AND @b = 1;
UPDATE `ai_dungeon_step` SET `flags` = 8192, `entries` = '5648,7247,7246', `comment` = 'pull group 5, stand pull from seq 8'
  WHERE `plan` = 'zulfarrak' AND `leg` = 3 AND `seq` = 9 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (1643.650)) < 0.05 AND ABS(`y` - (904.000)) < 0.05 AND ABS(`z` - (9.400)) < 0.05 AND ABS(`radius` - 10.000) < 0.05 AND `flags` = 0 AND `entries` = '5648,7247' AND @a = 1 AND @b = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 9, `idx` = 2
  WHERE `plan` = 'zulfarrak' AND `leg` = 3 AND `seq` = 12 AND `idx` = 4 AND `entry` = 7246 AND ABS(`x` - (1662.340)) < 0.05 AND ABS(`y` - (929.703)) < 0.05 AND ABS(`z` - (9.127)) < 0.05 AND `role` = 'pack' AND @a = 1 AND @b = 1;
-- leg 9: the group of 7246/8095 units is pulled from a stand and also owns spawn 20081578; the row of that spawn goes
UPDATE `ai_dungeon_step_unit` SET `seq` = 4
  WHERE `plan` = 'zulfarrak' AND `leg` = 9 AND `seq` = 3 AND `idx` = 0 AND `entry` = 8095 AND ABS(`x` - (1653.660)) < 0.05 AND ABS(`y` - (1214.470)) < 0.05 AND ABS(`z` - (9.240)) < 0.05 AND `role` = 'patrol' AND @c = 1 AND @d = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 4
  WHERE `plan` = 'zulfarrak' AND `leg` = 9 AND `seq` = 3 AND `idx` = 1 AND `entry` = 7246 AND ABS(`x` - (1649.430)) < 0.05 AND ABS(`y` - (1214.940)) < 0.05 AND ABS(`z` - (9.543)) < 0.05 AND `role` = 'pack' AND @c = 1 AND @d = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 4
  WHERE `plan` = 'zulfarrak' AND `leg` = 9 AND `seq` = 3 AND `idx` = 2 AND `entry` = 7246 AND ABS(`x` - (1652.630)) < 0.05 AND ABS(`y` - (1210.280)) < 0.05 AND ABS(`z` - (9.168)) < 0.05 AND `role` = 'pack' AND @c = 1 AND @d = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 4, `idx` = 3
  WHERE `plan` = 'zulfarrak' AND `leg` = 9 AND `seq` = 5 AND `idx` = 0 AND `entry` = 5649 AND ABS(`x` - (1652.060)) < 0.05 AND ABS(`y` - (1219.910)) < 0.05 AND ABS(`z` - (9.673)) < 0.05 AND `role` = 'pack' AND @c = 1 AND @d = 1;
DELETE FROM `ai_dungeon_step`
  WHERE `plan` = 'zulfarrak' AND `leg` = 9 AND `seq` = 5 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (1652.060)) < 0.05 AND ABS(`y` - (1219.910)) < 0.05 AND ABS(`z` - (9.670)) < 0.05 AND ABS(`radius` - 15.000) < 0.05 AND `flags` = 0 AND `entries` = '5649' AND @c = 1 AND @d = 1;
UPDATE `ai_dungeon_step` SET `kind` = 'move', `x` = 1636.0, `y` = 1193.0, `z` = 9.2, `radius` = 0, `entries` = '', `comment` = 'stand for pull group 2'
  WHERE `plan` = 'zulfarrak' AND `leg` = 9 AND `seq` = 3 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (1651.910)) < 0.05 AND ABS(`y` - (1213.230)) < 0.05 AND ABS(`z` - (9.320)) < 0.05 AND ABS(`radius` - 30.000) < 0.05 AND `flags` = 0 AND `entries` = '7246,8095' AND @c = 1 AND @d = 1;
UPDATE `ai_dungeon_step` SET `kind` = 'pull', `x` = 1651.91, `y` = 1213.23, `z` = 9.32, `radius` = 15, `flags` = 8192, `entries` = '7246,8095,5649', `comment` = 'pull group 2, stand pull from seq 3'
  WHERE `plan` = 'zulfarrak' AND `leg` = 9 AND `seq` = 4 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (1640.000)) < 0.05 AND ABS(`y` - (1205.000)) < 0.05 AND ABS(`z` - (9.200)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `flags` = 0 AND `entries` = '' AND @c = 1 AND @d = 1;
-- the rest of leg 9 closes the gap, lowest first
UPDATE `ai_dungeon_step` SET `seq` = 5
  WHERE `plan` = 'zulfarrak' AND `leg` = 9 AND `seq` = 6 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (1682.000)) < 0.05 AND ABS(`y` - (1226.000)) < 0.05 AND ABS(`z` - (9.200)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `flags` = 0 AND `entries` = '' AND @c = 1 AND @d = 1;
UPDATE `ai_dungeon_step` SET `seq` = 6
  WHERE `plan` = 'zulfarrak' AND `leg` = 9 AND `seq` = 7 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (1666.970)) < 0.05 AND ABS(`y` - (1233.600)) < 0.05 AND ABS(`z` - (9.410)) < 0.05 AND ABS(`radius` - 15.000) < 0.05 AND `flags` = 0 AND `entries` = '5649' AND @c = 1 AND @d = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 6
  WHERE `plan` = 'zulfarrak' AND `leg` = 9 AND `seq` = 7 AND `idx` = 0 AND `entry` = 5649 AND ABS(`x` - (1666.970)) < 0.05 AND ABS(`y` - (1233.600)) < 0.05 AND ABS(`z` - (9.409)) < 0.05 AND `role` = 'pack' AND @c = 1 AND @d = 1;
UPDATE `ai_dungeon_step` SET `seq` = 7
  WHERE `plan` = 'zulfarrak' AND `leg` = 9 AND `seq` = 8 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (1699.810)) < 0.05 AND ABS(`y` - (1233.840)) < 0.05 AND ABS(`z` - (8.960)) < 0.05 AND ABS(`radius` - 15.000) < 0.05 AND `flags` = 0 AND `entries` = '5649' AND @c = 1 AND @d = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 7
  WHERE `plan` = 'zulfarrak' AND `leg` = 9 AND `seq` = 8 AND `idx` = 0 AND `entry` = 5649 AND ABS(`x` - (1699.810)) < 0.05 AND ABS(`y` - (1233.840)) < 0.05 AND ABS(`z` - (8.961)) < 0.05 AND `role` = 'pack' AND @c = 1 AND @d = 1;
UPDATE `ai_dungeon_step` SET `seq` = 8
  WHERE `plan` = 'zulfarrak' AND `leg` = 9 AND `seq` = 9 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (1706.760)) < 0.05 AND ABS(`y` - (1248.030)) < 0.05 AND ABS(`z` - (9.880)) < 0.05 AND ABS(`radius` - 15.000) < 0.05 AND `flags` = 0 AND `entries` = '5650,7246' AND @c = 1 AND @d = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 8
  WHERE `plan` = 'zulfarrak' AND `leg` = 9 AND `seq` = 9 AND `idx` = 0 AND `entry` = 7246 AND ABS(`x` - (1713.240)) < 0.05 AND ABS(`y` - (1247.760)) < 0.05 AND ABS(`z` - (9.950)) < 0.05 AND `role` = 'pack' AND @c = 1 AND @d = 1;
UPDATE `ai_dungeon_step` SET `seq` = 9
  WHERE `plan` = 'zulfarrak' AND `leg` = 9 AND `seq` = 10 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (1714.380)) < 0.05 AND ABS(`y` - (1218.580)) < 0.05 AND ABS(`z` - (8.960)) < 0.05 AND ABS(`radius` - 15.000) < 0.05 AND `flags` = 0 AND `entries` = '5649' AND @c = 1 AND @d = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 9
  WHERE `plan` = 'zulfarrak' AND `leg` = 9 AND `seq` = 10 AND `idx` = 0 AND `entry` = 5649 AND ABS(`x` - (1714.380)) < 0.05 AND ABS(`y` - (1218.580)) < 0.05 AND ABS(`z` - (8.960)) < 0.05 AND `role` = 'pack' AND @c = 1 AND @d = 1;
UPDATE `ai_dungeon_step` SET `seq` = 10
  WHERE `plan` = 'zulfarrak' AND `leg` = 9 AND `seq` = 11 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (1706.000)) < 0.05 AND ABS(`y` - (1206.000)) < 0.05 AND ABS(`z` - (9.150)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `flags` = 0 AND `entries` = '' AND @c = 1 AND @d = 1;
UPDATE `ai_dungeon_step` SET `seq` = 11
  WHERE `plan` = 'zulfarrak' AND `leg` = 9 AND `seq` = 12 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (1690.667)) < 0.05 AND ABS(`y` - (1199.733)) < 0.05 AND ABS(`z` - (9.433)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `flags` = 0 AND `entries` = '' AND @c = 1 AND @d = 1;
UPDATE `ai_dungeon_step` SET `seq` = 12
  WHERE `plan` = 'zulfarrak' AND `leg` = 9 AND `seq` = 13 AND `kind` = 'boss' AND `entry` = 7273 AND ABS(`x` - (1702.580)) < 0.05 AND ABS(`y` - (1224.190)) < 0.05 AND ABS(`z` - (8.880)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `flags` = 0 AND `entries` = '' AND @c = 1 AND @d = 1;
COMMIT;
