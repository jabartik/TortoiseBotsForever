-- scholomance: map 289, 11 legs, 862 steps, 164 pull groups, 405 unit rows
-- Scholomance leg 6, the students' room before Vectus (TBF #1265, from the 852-step plan): 76 -> 86 rows in leg 6, 852 -> 862
-- steps. One stand pull per Student pack with a full rest and a stand move before each, in place of the old approach moves:
-- the 13 move and rest rows of seq 47-69 go, 23 new rows (rest, stand move, and the pull of the walking Student) come in, ten
-- pull rows become stand pulls (flags 16785408) at their new seq, and the Marduk, boss-approach and boss rows move +10.
-- Every unit of a stand-pull row is within 28.5 yd and in sight of its stand (flag 16777216 pauses otherwise).
-- Seq 49: the Student 20048949 WALKS path 800489490 and is pulled alone first from 136 61 (the old stand 144 45 has no sight
-- to the south of its loop); radius 3, because a group 23 Student stands 4.1 yd from the row point. Its unit row (the old
-- group 23 unit idx 2) moves to seq 49 and the units idx 3 and 4 of that row close the gap.
-- Vectus 10432 and Marduk 10433 are one formation: the row at seq 82 brings both.
-- WORKED LIVE as a segment, NOT in a full run, on core 0.1.41 and NOT yet on 0.1.43: the run from step 701 to step 740
-- with these final rows passed twice, the second time on a fresh instance (0 deaths, 0 wipes, 0 pauses, 1088 s and 1137 s;
-- Vectus dead each time). Earlier tries on the way to these
-- rows paused on rows that were then changed (stand points of the groups 22 and 23 and of the walking Student).
-- Counts: 852 -> 862 steps, 163 -> 164 pull groups, 405 unit rows unchanged (leg 6: 76 -> 86 rows).
-- Guards carry seq, kind, entry, coordinates, radius, flags and entries (ABS(col - v) < 0.05, never = on FLOAT); a second run
-- matches nothing (the old rows are gone) and the insert is ON DUPLICATE KEY UPDATE `seq` = `seq`. One transaction; never
-- edit once applied.
START TRANSACTION;
-- the 13 move and rest rows of leg 6 seq 47-69 (the old approach moves and the Vectus adds rests) go; the stand rows below replace them
DELETE FROM `ai_dungeon_step`
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 47 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (134.000)) < 0.05 AND ABS(`y` - (61.000)) < 0.05 AND ABS(`z` - (102.820)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `flags` = 0 AND `entries` = '';
DELETE FROM `ai_dungeon_step`
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 49 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (113.000)) < 0.05 AND ABS(`y` - (59.000)) < 0.05 AND ABS(`z` - (99.500)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `flags` = 0 AND `entries` = '';
DELETE FROM `ai_dungeon_step`
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 51 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (113.000)) < 0.05 AND ABS(`y` - (63.000)) < 0.05 AND ABS(`z` - (99.580)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `flags` = 0 AND `entries` = '';
DELETE FROM `ai_dungeon_step`
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 53 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (90.000)) < 0.05 AND ABS(`y` - (73.000)) < 0.05 AND ABS(`z` - (98.830)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `flags` = 0 AND `entries` = '';
DELETE FROM `ai_dungeon_step`
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 55 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (96.000)) < 0.05 AND ABS(`y` - (82.000)) < 0.05 AND ABS(`z` - (97.930)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `flags` = 0 AND `entries` = '';
DELETE FROM `ai_dungeon_step`
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 57 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (88.000)) < 0.05 AND ABS(`y` - (100.000)) < 0.05 AND ABS(`z` - (98.210)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `flags` = 0 AND `entries` = '';
DELETE FROM `ai_dungeon_step`
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 59 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (95.000)) < 0.05 AND ABS(`y` - (88.000)) < 0.05 AND ABS(`z` - (97.686)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `flags` = 0 AND `entries` = '';
DELETE FROM `ai_dungeon_step`
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 60 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (113.000)) < 0.05 AND ABS(`y` - (92.000)) < 0.05 AND ABS(`z` - (99.370)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `flags` = 0 AND `entries` = '';
DELETE FROM `ai_dungeon_step`
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 62 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (113.000)) < 0.05 AND ABS(`y` - (92.000)) < 0.05 AND ABS(`z` - (99.370)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `flags` = 0 AND `entries` = '';
DELETE FROM `ai_dungeon_step`
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 64 AND `kind` = 'rest' AND `entry` = 0 AND ABS(`x` - (113.000)) < 0.05 AND ABS(`y` - (92.000)) < 0.05 AND ABS(`z` - (99.370)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `flags` = 1048576 AND `entries` = '';
DELETE FROM `ai_dungeon_step`
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 65 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (113.000)) < 0.05 AND ABS(`y` - (92.000)) < 0.05 AND ABS(`z` - (99.370)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `flags` = 0 AND `entries` = '';
DELETE FROM `ai_dungeon_step`
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 67 AND `kind` = 'rest' AND `entry` = 0 AND ABS(`x` - (113.000)) < 0.05 AND ABS(`y` - (92.000)) < 0.05 AND ABS(`z` - (99.370)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `flags` = 1048576 AND `entries` = '';
DELETE FROM `ai_dungeon_step`
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 68 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (113.000)) < 0.05 AND ABS(`y` - (92.000)) < 0.05 AND ABS(`z` - (99.370)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `flags` = 0 AND `entries` = '';
-- the Marduk, boss-approach and boss rows (seq 70-75) move +10, highest first
UPDATE `ai_dungeon_step` SET `seq` = 85
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 75 AND `kind` = 'boss' AND `entry` = 10432 AND ABS(`x` - (143.481)) < 0.05 AND ABS(`y` - (99.096)) < 0.05 AND ABS(`z` - (104.659)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `flags` = 0 AND `entries` = '10433,10475';
UPDATE `ai_dungeon_step` SET `seq` = 84
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 74 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (128.000)) < 0.05 AND ABS(`y` - (105.000)) < 0.05 AND ABS(`z` - (102.400)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `flags` = 0 AND `entries` = '';
UPDATE `ai_dungeon_step` SET `seq` = 83
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 73 AND `kind` = 'rest' AND `entry` = 0 AND ABS(`x` - (118.240)) < 0.05 AND ABS(`y` - (114.610)) < 0.05 AND ABS(`z` - (101.710)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `flags` = 1048576 AND `entries` = '';
UPDATE `ai_dungeon_step` SET `seq` = 82
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 72 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (150.368)) < 0.05 AND ABS(`y` - (116.220)) < 0.05 AND ABS(`z` - (104.661)) < 0.05 AND ABS(`radius` - 5.000) < 0.05 AND `flags` = 67117056 AND `entries` = '10433';
UPDATE `ai_dungeon_step` SET `seq` = 81
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 71 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (127.000)) < 0.05 AND ABS(`y` - (112.000)) < 0.05 AND ABS(`z` - (101.800)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `flags` = 0 AND `entries` = '';
UPDATE `ai_dungeon_step` SET `seq` = 80
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 70 AND `kind` = 'rest' AND `entry` = 0 AND ABS(`x` - (118.240)) < 0.05 AND ABS(`y` - (114.610)) < 0.05 AND ABS(`z` - (101.710)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `flags` = 1048576 AND `entries` = '';
-- the pull rows become stand pulls (flags 16785408) at their new seq, highest first
UPDATE `ai_dungeon_step` SET `seq` = 79, `flags` = 16785408, `comment` = 'Vectus adds III: stand pull from 24 yd (36 yd from Vectus)'
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 69 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (133.800)) < 0.05 AND ABS(`y` - (86.300)) < 0.05 AND ABS(`z` - (102.200)) < 0.05 AND ABS(`radius` - 4.500) < 0.05 AND `flags` = 16785408 AND `entries` = '10475';
UPDATE `ai_dungeon_step` SET `seq` = 76, `flags` = 16785408, `comment` = 'Vectus adds II: stand pull from 25 yd'
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 66 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (125.000)) < 0.05 AND ABS(`y` - (80.500)) < 0.05 AND ABS(`z` - (101.800)) < 0.05 AND ABS(`radius` - 4.000) < 0.05 AND `flags` = 16785408 AND `entries` = '10475';
UPDATE `ai_dungeon_step` SET `seq` = 73, `flags` = 16785408, `comment` = 'Vectus adds I: stand pull from 23 yd (the old stand 113 92 was 9.4 yd from them)'
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 63 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (122.000)) < 0.05 AND ABS(`y` - (97.400)) < 0.05 AND ABS(`z` - (101.660)) < 0.05 AND ABS(`radius` - 5.000) < 0.05 AND `flags` = 16785408 AND `entries` = '10475';
UPDATE `ai_dungeon_step` SET `seq` = 70, `flags` = 16785408, `comment` = 'pull group 25: stand pull from the west, 23 yd clear of the Vectus adds'
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 61 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (118.240)) < 0.05 AND ABS(`y` - (114.610)) < 0.05 AND ABS(`z` - (101.710)) < 0.05 AND ABS(`radius` - 5.000) < 0.05 AND `flags` = 0 AND `entries` = '10475';
UPDATE `ai_dungeon_step` SET `seq` = 67, `flags` = 16785408, `comment` = 'pull group 24: stand pull from the south-west (may already be dead with group 23)'
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 58 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (105.330)) < 0.05 AND ABS(`y` - (110.350)) < 0.05 AND ABS(`z` - (98.870)) < 0.05 AND ABS(`radius` - 5.000) < 0.05 AND `flags` = 0 AND `entries` = '10475';
UPDATE `ai_dungeon_step` SET `seq` = 64, `flags` = 16785408, `comment` = 'pull group 23: stand pull from the south-west'
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 56 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (109.130)) < 0.05 AND ABS(`y` - (103.610)) < 0.05 AND ABS(`z` - (99.500)) < 0.05 AND ABS(`radius` - 7.400) < 0.05 AND `flags` = 0 AND `entries` = '10475';
UPDATE `ai_dungeon_step` SET `seq` = 61, `flags` = 16785408, `comment` = 'pull group 22: stand pull from the west (all three within 28 yd)'
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 54 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (97.970)) < 0.05 AND ABS(`y` - (95.530)) < 0.05 AND ABS(`z` - (97.660)) < 0.05 AND ABS(`radius` - 5.000) < 0.05 AND `flags` = 0 AND `entries` = '10475';
UPDATE `ai_dungeon_step` SET `seq` = 58, `flags` = 16785408, `comment` = 'pull group 21: stand pull from the south'
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 52 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (109.770)) < 0.05 AND ABS(`y` - (86.730)) < 0.05 AND ABS(`z` - (99.420)) < 0.05 AND ABS(`radius` - 5.700) < 0.05 AND `flags` = 0 AND `entries` = '10475';
UPDATE `ai_dungeon_step` SET `seq` = 55, `flags` = 16785408, `comment` = 'pull group 20: stand pull (stand 22 yd from the nearest live unit)'
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 50 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (96.040)) < 0.05 AND ABS(`y` - (75.030)) < 0.05 AND ABS(`z` - (97.840)) < 0.05 AND ABS(`radius` - 5.000) < 0.05 AND `flags` = 0 AND `entries` = '10475';
UPDATE `ai_dungeon_step` SET `seq` = 52, `flags` = 16785408, `comment` = 'pull group 19: stand pull from 136 61 (sight to all three, 24-28 yd, 22 yd from every other pack)'
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 48 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (111.420)) < 0.05 AND ABS(`y` - (67.520)) < 0.05 AND ABS(`z` - (99.270)) < 0.05 AND ABS(`radius` - 5.000) < 0.05 AND `flags` = 0 AND `entries` = '10475';
-- unit rows follow their rows, highest first
UPDATE `ai_dungeon_step_unit` SET `seq` = 85
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 75 AND `idx` = 2 AND `entry` = 10475 AND ABS(`x` - (136.103)) < 0.05 AND ABS(`y` - (87.324)) < 0.05 AND ABS(`z` - (102.130)) < 0.05 AND `role` = 'first';
UPDATE `ai_dungeon_step_unit` SET `seq` = 85
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 75 AND `idx` = 1 AND `entry` = 10433 AND ABS(`x` - (150.368)) < 0.05 AND ABS(`y` - (116.220)) < 0.05 AND ABS(`z` - (104.661)) < 0.05 AND `role` = 'first';
UPDATE `ai_dungeon_step_unit` SET `seq` = 85
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 75 AND `idx` = 0 AND `entry` = 10432 AND ABS(`x` - (143.481)) < 0.05 AND ABS(`y` - (99.096)) < 0.05 AND ABS(`z` - (104.659)) < 0.05 AND `role` = 'boss';
UPDATE `ai_dungeon_step_unit` SET `seq` = 82
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 72 AND `idx` = 0 AND `entry` = 10433 AND ABS(`x` - (150.368)) < 0.05 AND ABS(`y` - (116.220)) < 0.05 AND ABS(`z` - (104.661)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 79
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 69 AND `idx` = 2 AND `entry` = 10475 AND ABS(`x` - (136.103)) < 0.05 AND ABS(`y` - (87.324)) < 0.05 AND ABS(`z` - (102.130)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 79
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 69 AND `idx` = 1 AND `entry` = 10475 AND ABS(`x` - (133.769)) < 0.05 AND ABS(`y` - (82.966)) < 0.05 AND ABS(`z` - (102.423)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 79
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 69 AND `idx` = 0 AND `entry` = 10475 AND ABS(`x` - (131.626)) < 0.05 AND ABS(`y` - (86.589)) < 0.05 AND ABS(`z` - (102.056)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 76
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 66 AND `idx` = 1 AND `entry` = 10475 AND ABS(`x` - (123.590)) < 0.05 AND ABS(`y` - (79.761)) < 0.05 AND ABS(`z` - (101.698)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 76
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 66 AND `idx` = 0 AND `entry` = 10475 AND ABS(`x` - (126.328)) < 0.05 AND ABS(`y` - (81.184)) < 0.05 AND ABS(`z` - (101.868)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 73
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 63 AND `idx` = 2 AND `entry` = 10475 AND ABS(`x` - (123.500)) < 0.05 AND ABS(`y` - (99.315)) < 0.05 AND ABS(`z` - (102.006)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 73
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 63 AND `idx` = 1 AND `entry` = 10475 AND ABS(`x` - (120.956)) < 0.05 AND ABS(`y` - (97.073)) < 0.05 AND ABS(`z` - (101.359)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 73
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 63 AND `idx` = 0 AND `entry` = 10475 AND ABS(`x` - (123.570)) < 0.05 AND ABS(`y` - (95.889)) < 0.05 AND ABS(`z` - (101.615)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 70
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 61 AND `idx` = 1 AND `entry` = 10475 AND ABS(`x` - (118.181)) < 0.05 AND ABS(`y` - (113.647)) < 0.05 AND ABS(`z` - (101.827)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 70
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 61 AND `idx` = 0 AND `entry` = 10475 AND ABS(`x` - (118.303)) < 0.05 AND ABS(`y` - (115.577)) < 0.05 AND ABS(`z` - (101.587)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 67
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 58 AND `idx` = 0 AND `entry` = 10475 AND ABS(`x` - (105.327)) < 0.05 AND ABS(`y` - (110.351)) < 0.05 AND ABS(`z` - (98.868)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 64
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 56 AND `idx` = 4 AND `entry` = 10475 AND ABS(`x` - (107.033)) < 0.05 AND ABS(`y` - (106.829)) < 0.05 AND ABS(`z` - (99.136)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 64
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 56 AND `idx` = 3 AND `entry` = 10475 AND ABS(`x` - (110.434)) < 0.05 AND ABS(`y` - (101.785)) < 0.05 AND ABS(`z` - (100.110)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 64
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 56 AND `idx` = 2 AND `entry` = 10475 AND ABS(`x` - (114.406)) < 0.05 AND ABS(`y` - (102.712)) < 0.05 AND ABS(`z` - (99.744)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 64
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 56 AND `idx` = 1 AND `entry` = 10475 AND ABS(`x` - (103.822)) < 0.05 AND ABS(`y` - (106.933)) < 0.05 AND ABS(`z` - (98.617)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 64
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 56 AND `idx` = 0 AND `entry` = 10475 AND ABS(`x` - (110.053)) < 0.05 AND ABS(`y` - (98.802)) < 0.05 AND ABS(`z` - (99.799)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 61
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 54 AND `idx` = 2 AND `entry` = 10475 AND ABS(`x` - (99.990)) < 0.05 AND ABS(`y` - (95.131)) < 0.05 AND ABS(`z` - (97.758)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 61
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 54 AND `idx` = 1 AND `entry` = 10475 AND ABS(`x` - (96.798)) < 0.05 AND ABS(`y` - (93.903)) < 0.05 AND ABS(`z` - (97.416)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 61
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 54 AND `idx` = 0 AND `entry` = 10475 AND ABS(`x` - (97.126)) < 0.05 AND ABS(`y` - (97.560)) < 0.05 AND ABS(`z` - (97.806)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 58
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 52 AND `idx` = 3 AND `entry` = 10475 AND ABS(`x` - (110.395)) < 0.05 AND ABS(`y` - (87.146)) < 0.05 AND ABS(`z` - (99.826)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 58
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 52 AND `idx` = 2 AND `entry` = 10475 AND ABS(`x` - (105.698)) < 0.05 AND ABS(`y` - (88.608)) < 0.05 AND ABS(`z` - (98.277)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 58
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 52 AND `idx` = 1 AND `entry` = 10475 AND ABS(`x` - (112.661)) < 0.05 AND ABS(`y` - (86.179)) < 0.05 AND ABS(`z` - (99.656)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 58
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 52 AND `idx` = 0 AND `entry` = 10475 AND ABS(`x` - (110.322)) < 0.05 AND ABS(`y` - (84.986)) < 0.05 AND ABS(`z` - (99.923)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 55
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 50 AND `idx` = 2 AND `entry` = 10475 AND ABS(`x` - (95.285)) < 0.05 AND ABS(`y` - (76.509)) < 0.05 AND ABS(`z` - (97.787)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 55
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 50 AND `idx` = 1 AND `entry` = 10475 AND ABS(`x` - (97.925)) < 0.05 AND ABS(`y` - (75.088)) < 0.05 AND ABS(`z` - (97.963)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 55
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 50 AND `idx` = 0 AND `entry` = 10475 AND ABS(`x` - (94.899)) < 0.05 AND ABS(`y` - (73.505)) < 0.05 AND ABS(`z` - (97.776)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 52
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 48 AND `idx` = 2 AND `entry` = 10475 AND ABS(`x` - (113.776)) < 0.05 AND ABS(`y` - (68.913)) < 0.05 AND ABS(`z` - (99.834)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 52
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 48 AND `idx` = 1 AND `entry` = 10475 AND ABS(`x` - (109.245)) < 0.05 AND ABS(`y` - (68.803)) < 0.05 AND ABS(`z` - (98.938)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 52
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 48 AND `idx` = 0 AND `entry` = 10475 AND ABS(`x` - (111.239)) < 0.05 AND ABS(`y` - (64.838)) < 0.05 AND ABS(`z` - (99.035)) < 0.05 AND `role` = 'pack';
-- the walking Student (unit idx 2 of the old group 23 row, now seq 64) is the only unit of the new seq 49 row; idx 3 and 4 close the gap
UPDATE `ai_dungeon_step_unit` SET `seq` = 49, `idx` = 0
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 64 AND `idx` = 2 AND `entry` = 10475 AND ABS(`x` - (114.406)) < 0.05 AND ABS(`y` - (102.712)) < 0.05 AND ABS(`z` - (99.744)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `idx` = 2
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 64 AND `idx` = 3 AND `entry` = 10475 AND ABS(`x` - (110.434)) < 0.05 AND ABS(`y` - (101.785)) < 0.05 AND ABS(`z` - (100.110)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `idx` = 3
  WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 64 AND `idx` = 4 AND `entry` = 10475 AND ABS(`x` - (107.033)) < 0.05 AND ABS(`y` - (106.829)) < 0.05 AND ABS(`z` - (99.136)) < 0.05 AND `role` = 'pack';
-- the new rows: a full rest and a stand move before every stand pull, and the walking Student's pull at seq 49 (no-op where the key exists)
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`) VALUES
('scholomance', 6, 47, 'rest', 0, 136.000, 61.000, 102.900, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines at the stand before the patroller'),
('scholomance', 6, 48, 'move', 0, 136.000, 61.000, 102.900, 0.000, 0, 0, 0, 0, '', 'stand (a stand pull needs a move row right before it)'),
('scholomance', 6, 49, 'pull', 0, 114.400, 102.700, 99.700, 3.000, 0, 0, 16785408, 0, '10475', 'pull the walking Student 20048949 ALONE first (path 800489490, 38 s lap, passes 10 yd from the stand)'),
('scholomance', 6, 50, 'rest', 0, 136.000, 61.000, 102.900, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines at the stand before pull 48'),
('scholomance', 6, 51, 'move', 0, 136.000, 61.000, 102.900, 0.000, 0, 0, 0, 0, '', 'stand (a stand pull needs a move row right before it)'),
('scholomance', 6, 53, 'rest', 0, 114.000, 60.000, 100.516, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines at the stand before pull 50'),
('scholomance', 6, 54, 'move', 0, 114.000, 60.000, 100.516, 0.000, 0, 0, 0, 0, '', 'stand (a stand pull needs a move row right before it)'),
('scholomance', 6, 56, 'rest', 0, 110.000, 60.000, 99.504, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines at the stand before pull 52'),
('scholomance', 6, 57, 'move', 0, 110.000, 60.000, 99.504, 0.000, 0, 0, 0, 0, '', 'stand (a stand pull needs a move row right before it)'),
('scholomance', 6, 59, 'rest', 0, 92.000, 70.000, 98.540, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines at the stand before pull 54'),
('scholomance', 6, 60, 'move', 0, 92.000, 70.000, 98.540, 0.000, 0, 0, 0, 0, '', 'stand (a stand pull needs a move row right before it)'),
('scholomance', 6, 62, 'rest', 0, 94.000, 82.000, 98.420, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines at the stand before pull 56'),
('scholomance', 6, 63, 'move', 0, 94.000, 82.000, 98.420, 0.000, 0, 0, 0, 0, '', 'stand (a stand pull needs a move row right before it)'),
('scholomance', 6, 65, 'rest', 0, 100.000, 84.000, 98.531, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines at the stand before pull 58'),
('scholomance', 6, 66, 'move', 0, 100.000, 84.000, 98.531, 0.000, 0, 0, 0, 0, '', 'stand (a stand pull needs a move row right before it)'),
('scholomance', 6, 68, 'rest', 0, 98.000, 96.000, 98.067, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines at the stand before pull 61'),
('scholomance', 6, 69, 'move', 0, 98.000, 96.000, 98.067, 0.000, 0, 0, 0, 0, '', 'stand (a stand pull needs a move row right before it)'),
('scholomance', 6, 71, 'rest', 0, 98.000, 96.000, 98.067, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines at the stand before pull 63'),
('scholomance', 6, 72, 'move', 0, 98.000, 96.000, 98.067, 0.000, 0, 0, 0, 0, '', 'stand (a stand pull needs a move row right before it)'),
('scholomance', 6, 74, 'rest', 0, 102.000, 92.000, 98.524, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines at the stand before pull 66'),
('scholomance', 6, 75, 'move', 0, 102.000, 92.000, 98.524, 0.000, 0, 0, 0, 0, '', 'stand (a stand pull needs a move row right before it)'),
('scholomance', 6, 77, 'rest', 0, 108.000, 92.000, 98.857, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines at the stand before pull 69'),
('scholomance', 6, 78, 'move', 0, 108.000, 92.000, 98.857, 0.000, 0, 0, 0, 0, '', 'stand (a stand pull needs a move row right before it)')
ON DUPLICATE KEY UPDATE `seq` = `seq`;
COMMIT;
