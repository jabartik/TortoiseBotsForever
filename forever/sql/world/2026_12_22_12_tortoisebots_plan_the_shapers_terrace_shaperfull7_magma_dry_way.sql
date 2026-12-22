-- the_shapers_terrace: map 3001, 6 legs, 197 steps, 172 pull groups, 341 unit rows
-- The Shaper's Terrace leg 2 (TBF #1265): a dry way round the magma pool before the pull of group 8 (261779, leg 2 seq 9).
-- The committed plan walked the party straight to that pull; on the live run the way from the entrance side crosses a
-- magma pool at about -5857 -1305 (z -7.0): the tank was killed by the environment at step 119, the walk then paused
-- three times with "no walkable path avoids it" (deaths 5, pauses 3, run stopped at step 119 of 195).
-- Two new via moves, leg 2 seq 9 (-5849.4 -1334.0 -2.5) and seq 10 (-5835.0 -1331.0 -5.2), lead to the pull from the
-- south, on dry ground; the pull of group 8 moves from seq 9 to seq 11 and every leg 2 row from seq 9 on shifts by +2
-- (steps and unit rows, seq 9-25 -> 11-27); legs 0, 1, 3, 4, 5 and leg 2 seq 0-8 are untouched.
-- Counts: 195 -> 197 steps, 172 pull groups and 341 unit rows unchanged (17 step rows and 21 unit rows shift, 2 rows are new).
-- WORKED LIVE, in two parts (not one full run): the part from the start to step 119 ran on the plan WITHOUT this change
-- (0 deaths, 0 pauses up to step 119); the part from step 119 to the end ran WITH it, from a prepared party at the pool:
-- steps 119-197, 4 bosses dead, 0 deaths, 0 pauses, 0 wipes, 4045 s.
-- Guards carry kind, entry, coordinates, radius, flags and entries (ABS(col - v) < 0.05, never = on FLOAT); rows are shifted
-- highest first so no key is taken twice. A second run matches nothing; the insert is ON DUPLICATE KEY UPDATE `seq` = `seq`.
-- One transaction; never edit once applied.
START TRANSACTION;
-- leg 2 unit rows from seq 9 on: +2, highest first
UPDATE `ai_dungeon_step_unit` SET `seq` = 27
  WHERE `plan`='the_shapers_terrace' AND `leg`=2 AND `seq`=25 AND `idx`=0 AND `entry`=261812 AND ABS(`x` - (-5952.41))<0.05 AND ABS(`y` - (-1463.46))<0.05 AND ABS(`z` - (8.573))<0.05 AND `role`='boss';
UPDATE `ai_dungeon_step_unit` SET `seq` = 26
  WHERE `plan`='the_shapers_terrace' AND `leg`=2 AND `seq`=24 AND `idx`=0 AND `entry`=272321 AND ABS(`x` - (-5833.44))<0.05 AND ABS(`y` - (-1472.9))<0.05 AND ABS(`z` - (9.152))<0.05 AND `role`='pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 25
  WHERE `plan`='the_shapers_terrace' AND `leg`=2 AND `seq`=23 AND `idx`=0 AND `entry`=272321 AND ABS(`x` - (-5876.17))<0.05 AND ABS(`y` - (-1482.3))<0.05 AND ABS(`z` - (9.164))<0.05 AND `role`='pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 24
  WHERE `plan`='the_shapers_terrace' AND `leg`=2 AND `seq`=22 AND `idx`=0 AND `entry`=262164 AND ABS(`x` - (-5916.56))<0.05 AND ABS(`y` - (-1477.07))<0.05 AND ABS(`z` - (8.777))<0.05 AND `role`='pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 23
  WHERE `plan`='the_shapers_terrace' AND `leg`=2 AND `seq`=21 AND `idx`=1 AND `entry`=261785 AND ABS(`x` - (-5883.32))<0.05 AND ABS(`y` - (-1440.74))<0.05 AND ABS(`z` - (10.412))<0.05 AND `role`='pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 23
  WHERE `plan`='the_shapers_terrace' AND `leg`=2 AND `seq`=21 AND `idx`=0 AND `entry`=261784 AND ABS(`x` - (-5874.8))<0.05 AND ABS(`y` - (-1432.89))<0.05 AND ABS(`z` - (11.432))<0.05 AND `role`='pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 22
  WHERE `plan`='the_shapers_terrace' AND `leg`=2 AND `seq`=20 AND `idx`=0 AND `entry`=261785 AND ABS(`x` - (-5956.28))<0.05 AND ABS(`y` - (-1413.48))<0.05 AND ABS(`z` - (11.702))<0.05 AND `role`='pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 21
  WHERE `plan`='the_shapers_terrace' AND `leg`=2 AND `seq`=19 AND `idx`=0 AND `entry`=261785 AND ABS(`x` - (-5965.37))<0.05 AND ABS(`y` - (-1393.39))<0.05 AND ABS(`z` - (10.831))<0.05 AND `role`='pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 20
  WHERE `plan`='the_shapers_terrace' AND `leg`=2 AND `seq`=18 AND `idx`=0 AND `entry`=261784 AND ABS(`x` - (-5938.68))<0.05 AND ABS(`y` - (-1400.04))<0.05 AND ABS(`z` - (10.882))<0.05 AND `role`='pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 19
  WHERE `plan`='the_shapers_terrace' AND `leg`=2 AND `seq`=17 AND `idx`=0 AND `entry`=261783 AND ABS(`x` - (-5905.89))<0.05 AND ABS(`y` - (-1412.79))<0.05 AND ABS(`z` - (3.923))<0.05 AND `role`='pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 18
  WHERE `plan`='the_shapers_terrace' AND `leg`=2 AND `seq`=16 AND `idx`=2 AND `entry`=279811 AND ABS(`x` - (-5874.32))<0.05 AND ABS(`y` - (-1326.76))<0.05 AND ABS(`z` - (3.955))<0.05 AND `role`='pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 18
  WHERE `plan`='the_shapers_terrace' AND `leg`=2 AND `seq`=16 AND `idx`=1 AND `entry`=279811 AND ABS(`x` - (-5877.44))<0.05 AND ABS(`y` - (-1333.11))<0.05 AND ABS(`z` - (2.658))<0.05 AND `role`='pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 18
  WHERE `plan`='the_shapers_terrace' AND `leg`=2 AND `seq`=16 AND `idx`=0 AND `entry`=279811 AND ABS(`x` - (-5883.22))<0.05 AND ABS(`y` - (-1328.06))<0.05 AND ABS(`z` - (5.301))<0.05 AND `role`='pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 17
  WHERE `plan`='the_shapers_terrace' AND `leg`=2 AND `seq`=15 AND `idx`=0 AND `entry`=262166 AND ABS(`x` - (-5888.17))<0.05 AND ABS(`y` - (-1361.65))<0.05 AND ABS(`z` - (4.448))<0.05 AND `role`='pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 16
  WHERE `plan`='the_shapers_terrace' AND `leg`=2 AND `seq`=14 AND `idx`=1 AND `entry`=262164 AND ABS(`x` - (-5837.65))<0.05 AND ABS(`y` - (-1362.3))<0.05 AND ABS(`z` - (-5.06))<0.05 AND `role`='pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 16
  WHERE `plan`='the_shapers_terrace' AND `leg`=2 AND `seq`=14 AND `idx`=0 AND `entry`=262164 AND ABS(`x` - (-5843.51))<0.05 AND ABS(`y` - (-1363.76))<0.05 AND ABS(`z` - (-4.306))<0.05 AND `role`='pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 15
  WHERE `plan`='the_shapers_terrace' AND `leg`=2 AND `seq`=13 AND `idx`=0 AND `entry`=262164 AND ABS(`x` - (-5881.23))<0.05 AND ABS(`y` - (-1373.17))<0.05 AND ABS(`z` - (0.468))<0.05 AND `role`='pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 14
  WHERE `plan`='the_shapers_terrace' AND `leg`=2 AND `seq`=12 AND `idx`=0 AND `entry`=261783 AND ABS(`x` - (-5868.26))<0.05 AND ABS(`y` - (-1386.24))<0.05 AND ABS(`z` - (1.264))<0.05 AND `role`='pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 13
  WHERE `plan`='the_shapers_terrace' AND `leg`=2 AND `seq`=11 AND `idx`=0 AND `entry`=261781 AND ABS(`x` - (-5778.85))<0.05 AND ABS(`y` - (-1344.57))<0.05 AND ABS(`z` - (-7.186))<0.05 AND `role`='pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 12
  WHERE `plan`='the_shapers_terrace' AND `leg`=2 AND `seq`=10 AND `idx`=0 AND `entry`=279811 AND ABS(`x` - (-5908.33))<0.05 AND ABS(`y` - (-1316.67))<0.05 AND ABS(`z` - (8.559))<0.05 AND `role`='pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 11
  WHERE `plan`='the_shapers_terrace' AND `leg`=2 AND `seq`=9 AND `idx`=0 AND `entry`=261779 AND ABS(`x` - (-5816.62))<0.05 AND ABS(`y` - (-1315.02))<0.05 AND ABS(`z` - (-6.042))<0.05 AND `role`='pack';
-- leg 2 steps from seq 9 on: +2, highest first
UPDATE `ai_dungeon_step` SET `seq` = 27
  WHERE `plan`='the_shapers_terrace' AND `leg`=2 AND `seq`=25 AND `kind`='boss' AND `entry`=261812 AND ABS(`x` - (-5952.41))<0.05 AND ABS(`y` - (-1463.46))<0.05 AND ABS(`z` - (8.573))<0.05 AND ABS(`radius` - (0))<0.05 AND `flags`=0 AND `entries`='';
UPDATE `ai_dungeon_step` SET `seq` = 26
  WHERE `plan`='the_shapers_terrace' AND `leg`=2 AND `seq`=24 AND `kind`='pull' AND `entry`=0 AND ABS(`x` - (-5833.44))<0.05 AND ABS(`y` - (-1472.9))<0.05 AND ABS(`z` - (9.15))<0.05 AND ABS(`radius` - (10))<0.05 AND `flags`=0 AND `entries`='272321';
UPDATE `ai_dungeon_step` SET `seq` = 25
  WHERE `plan`='the_shapers_terrace' AND `leg`=2 AND `seq`=23 AND `kind`='pull' AND `entry`=0 AND ABS(`x` - (-5876.17))<0.05 AND ABS(`y` - (-1482.3))<0.05 AND ABS(`z` - (9.16))<0.05 AND ABS(`radius` - (10))<0.05 AND `flags`=0 AND `entries`='272321';
UPDATE `ai_dungeon_step` SET `seq` = 24
  WHERE `plan`='the_shapers_terrace' AND `leg`=2 AND `seq`=22 AND `kind`='pull' AND `entry`=0 AND ABS(`x` - (-5916.56))<0.05 AND ABS(`y` - (-1477.07))<0.05 AND ABS(`z` - (8.78))<0.05 AND ABS(`radius` - (10))<0.05 AND `flags`=0 AND `entries`='262164';
UPDATE `ai_dungeon_step` SET `seq` = 23
  WHERE `plan`='the_shapers_terrace' AND `leg`=2 AND `seq`=21 AND `kind`='pull' AND `entry`=0 AND ABS(`x` - (-5879.06))<0.05 AND ABS(`y` - (-1436.82))<0.05 AND ABS(`z` - (10.92))<0.05 AND ABS(`radius` - (15.9))<0.05 AND `flags`=0 AND `entries`='261784,261785';
UPDATE `ai_dungeon_step` SET `seq` = 22
  WHERE `plan`='the_shapers_terrace' AND `leg`=2 AND `seq`=20 AND `kind`='pull' AND `entry`=0 AND ABS(`x` - (-5956.28))<0.05 AND ABS(`y` - (-1413.48))<0.05 AND ABS(`z` - (11.7))<0.05 AND ABS(`radius` - (10))<0.05 AND `flags`=0 AND `entries`='261785';
UPDATE `ai_dungeon_step` SET `seq` = 21
  WHERE `plan`='the_shapers_terrace' AND `leg`=2 AND `seq`=19 AND `kind`='pull' AND `entry`=0 AND ABS(`x` - (-5965.37))<0.05 AND ABS(`y` - (-1393.39))<0.05 AND ABS(`z` - (10.83))<0.05 AND ABS(`radius` - (10))<0.05 AND `flags`=0 AND `entries`='261785';
UPDATE `ai_dungeon_step` SET `seq` = 20
  WHERE `plan`='the_shapers_terrace' AND `leg`=2 AND `seq`=18 AND `kind`='pull' AND `entry`=0 AND ABS(`x` - (-5938.68))<0.05 AND ABS(`y` - (-1400.04))<0.05 AND ABS(`z` - (10.88))<0.05 AND ABS(`radius` - (10))<0.05 AND `flags`=0 AND `entries`='261784';
UPDATE `ai_dungeon_step` SET `seq` = 19
  WHERE `plan`='the_shapers_terrace' AND `leg`=2 AND `seq`=17 AND `kind`='pull' AND `entry`=0 AND ABS(`x` - (-5905.89))<0.05 AND ABS(`y` - (-1412.79))<0.05 AND ABS(`z` - (3.92))<0.05 AND ABS(`radius` - (10))<0.05 AND `flags`=0 AND `entries`='261783';
UPDATE `ai_dungeon_step` SET `seq` = 18
  WHERE `plan`='the_shapers_terrace' AND `leg`=2 AND `seq`=16 AND `kind`='pull' AND `entry`=0 AND ABS(`x` - (-5878.33))<0.05 AND ABS(`y` - (-1329.31))<0.05 AND ABS(`z` - (3.97))<0.05 AND ABS(`radius` - (15.3))<0.05 AND `flags`=0 AND `entries`='279811';
UPDATE `ai_dungeon_step` SET `seq` = 17
  WHERE `plan`='the_shapers_terrace' AND `leg`=2 AND `seq`=15 AND `kind`='pull' AND `entry`=0 AND ABS(`x` - (-5888.17))<0.05 AND ABS(`y` - (-1361.65))<0.05 AND ABS(`z` - (4.45))<0.05 AND ABS(`radius` - (10))<0.05 AND `flags`=0 AND `entries`='262166';
UPDATE `ai_dungeon_step` SET `seq` = 16
  WHERE `plan`='the_shapers_terrace' AND `leg`=2 AND `seq`=14 AND `kind`='pull' AND `entry`=0 AND ABS(`x` - (-5840.58))<0.05 AND ABS(`y` - (-1363.03))<0.05 AND ABS(`z` - (-4.68))<0.05 AND ABS(`radius` - (13.1))<0.05 AND `flags`=0 AND `entries`='262164';
UPDATE `ai_dungeon_step` SET `seq` = 15
  WHERE `plan`='the_shapers_terrace' AND `leg`=2 AND `seq`=13 AND `kind`='pull' AND `entry`=0 AND ABS(`x` - (-5881.23))<0.05 AND ABS(`y` - (-1373.17))<0.05 AND ABS(`z` - (0.47))<0.05 AND ABS(`radius` - (10))<0.05 AND `flags`=0 AND `entries`='262164';
UPDATE `ai_dungeon_step` SET `seq` = 14
  WHERE `plan`='the_shapers_terrace' AND `leg`=2 AND `seq`=12 AND `kind`='pull' AND `entry`=0 AND ABS(`x` - (-5868.26))<0.05 AND ABS(`y` - (-1386.24))<0.05 AND ABS(`z` - (1.26))<0.05 AND ABS(`radius` - (10))<0.05 AND `flags`=0 AND `entries`='261783';
UPDATE `ai_dungeon_step` SET `seq` = 13
  WHERE `plan`='the_shapers_terrace' AND `leg`=2 AND `seq`=11 AND `kind`='pull' AND `entry`=0 AND ABS(`x` - (-5778.85))<0.05 AND ABS(`y` - (-1344.57))<0.05 AND ABS(`z` - (-7.19))<0.05 AND ABS(`radius` - (10))<0.05 AND `flags`=0 AND `entries`='261781';
UPDATE `ai_dungeon_step` SET `seq` = 12
  WHERE `plan`='the_shapers_terrace' AND `leg`=2 AND `seq`=10 AND `kind`='pull' AND `entry`=0 AND ABS(`x` - (-5908.33))<0.05 AND ABS(`y` - (-1316.67))<0.05 AND ABS(`z` - (8.56))<0.05 AND ABS(`radius` - (10))<0.05 AND `flags`=0 AND `entries`='279811';
UPDATE `ai_dungeon_step` SET `seq` = 11
  WHERE `plan`='the_shapers_terrace' AND `leg`=2 AND `seq`=9 AND `kind`='pull' AND `entry`=0 AND ABS(`x` - (-5816.62))<0.05 AND ABS(`y` - (-1315.02))<0.05 AND ABS(`z` - (-6.04))<0.05 AND ABS(`radius` - (10))<0.05 AND `flags`=0 AND `entries`='261779';
-- the two new dry-way moves at seq 9 and 10 (no-op where the keys exist)
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`) VALUES
('the_shapers_terrace', 2, 9, 'move', 0, -5849.400, -1334.000, -2.500, 0.000, 0, 0, 0, 0, '', 'via: dry way round the magma pool to pull group 8'),
('the_shapers_terrace', 2, 10, 'move', 0, -5835.000, -1331.000, -5.200, 0.000, 0, 0, 0, 0, '', 'via: dry way round the magma pool to pull group 8')
ON DUPLICATE KEY UPDATE `seq` = `seq`;
COMMIT;
