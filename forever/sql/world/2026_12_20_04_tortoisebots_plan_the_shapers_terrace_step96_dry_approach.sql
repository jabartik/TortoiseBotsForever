-- the_shapers_terrace: map 3001, 6 legs, 195 steps, 172 pull groups, 341 unit rows
-- The Shaper's Terrace leg 1 (TBF #1265): a dry approach for the pull of 262027 at step 96 (leg 1 seq 18, pull group 14).
-- Live copy B paused at step 96: the pull's computed approach point -5776.1 -1223.7 -6.0 (from the party at about
-- -5746 -1250 -6.5) lies in the tar pool; navmesh path-check from the party to the pull crosses magma (ground|magma) at
-- about -5772 -1225. Copy A's fix4 had already moved the row point to -5808 -1192 -5.55 (dry ground west of the pack).
-- (a) leg 1 seq 18 takes the fix4 point -5808.000 -1192.000 -5.550 (the unit row stays on the real spawn at -5798.7 -1191.08).
-- (b) two new moves: leg 1 seq 18 -5783.000 -1245.000 -6.000 (dry ground south-west of the pool, 37.6 yd from the party) and seq 19 -5788.000 -1196.000 -5.990
--     (south-east of the pack, 11.8 yd from it); the run then approaches the pull from the east, not from the south, where a
--     straight walk to the pull point would pass 4.7 yd from the next 262027 pack at -5808.87 -1203.00.
--     path-check (server filter, map 3001), every leg ground only and complete: party -> seq 18 37.6 yd; seq 18 -> seq 19 49.3 yd;
--     seq 19 -> pull point 20.5 yd. The straight walks stay 11+ yd from every later pack (the plan clearance check).
-- The pull of group 14 moves from seq 18 to seq 20 and every leg 1 row from seq 18 on shifts by +2 (steps and unit rows,
-- seq 18-29 -> 20-31); legs 0, 2-5 are untouched. Counts: 193 -> 195 steps, 172 pull groups, 341 unit rows unchanged.
-- Guards carry kind, entry, coordinates and radius (ABS(col - v) < 0.05, never = on FLOAT), flags, entries; seq 18 has two UPDATEs (the old row point, or the fix4 point
-- a live copy already carries). A second run matches nothing; the insert is ON DUPLICATE KEY UPDATE
-- `seq` = `seq`. One transaction; never edit once applied.
START TRANSACTION;
-- leg 1 unit rows from seq 18 on: +2, highest first
UPDATE `ai_dungeon_step_unit` SET `seq` = 31
  WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 29 AND `idx` = 0 AND `entry` = 261813 AND ABS(`x` - (-5908.770)) < 0.05 AND ABS(`y` - (-1192.190)) < 0.05 AND ABS(`z` - 6.796) < 0.05 AND `role` = 'boss';
UPDATE `ai_dungeon_step_unit` SET `seq` = 30
  WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 28 AND `idx` = 2 AND `entry` = 279811 AND ABS(`x` - (-5885.880)) < 0.05 AND ABS(`y` - (-1132.680)) < 0.05 AND ABS(`z` - 8.393) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 30
  WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 28 AND `idx` = 1 AND `entry` = 279811 AND ABS(`x` - (-5893.510)) < 0.05 AND ABS(`y` - (-1143.120)) < 0.05 AND ABS(`z` - 8.065) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 30
  WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 28 AND `idx` = 0 AND `entry` = 279811 AND ABS(`x` - (-5897.040)) < 0.05 AND ABS(`y` - (-1131.680)) < 0.05 AND ABS(`z` - 8.717) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 29
  WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 27 AND `idx` = 1 AND `entry` = 261771 AND ABS(`x` - (-5866.710)) < 0.05 AND ABS(`y` - (-1144.950)) < 0.05 AND ABS(`z` - 4.519) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 29
  WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 27 AND `idx` = 0 AND `entry` = 261771 AND ABS(`x` - (-5867.900)) < 0.05 AND ABS(`y` - (-1145.580)) < 0.05 AND ABS(`z` - 4.228) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 28
  WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 26 AND `idx` = 1 AND `entry` = 253215 AND ABS(`x` - (-5854.020)) < 0.05 AND ABS(`y` - (-1110.330)) < 0.05 AND ABS(`z` - 9.929) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 28
  WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 26 AND `idx` = 0 AND `entry` = 253215 AND ABS(`x` - (-5864.410)) < 0.05 AND ABS(`y` - (-1108.660)) < 0.05 AND ABS(`z` - 10.369) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 27
  WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 25 AND `idx` = 1 AND `entry` = 261781 AND ABS(`x` - (-5843.020)) < 0.05 AND ABS(`y` - (-1226.770)) < 0.05 AND ABS(`z` - (-7.260)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 27
  WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 25 AND `idx` = 0 AND `entry` = 261773 AND ABS(`x` - (-5852.880)) < 0.05 AND ABS(`y` - (-1226.700)) < 0.05 AND ABS(`z` - (-6.442)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 26
  WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 24 AND `idx` = 0 AND `entry` = 262027 AND ABS(`x` - (-5834.010)) < 0.05 AND ABS(`y` - (-1202.680)) < 0.05 AND ABS(`z` - (-4.389)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 25
  WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 23 AND `idx` = 0 AND `entry` = 261779 AND ABS(`x` - (-5833.190)) < 0.05 AND ABS(`y` - (-1216.070)) < 0.05 AND ABS(`z` - (-5.027)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 24
  WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 22 AND `idx` = 0 AND `entry` = 261750 AND ABS(`x` - (-5819.800)) < 0.05 AND ABS(`y` - (-1182.020)) < 0.05 AND ABS(`z` - (-3.184)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 23
  WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 21 AND `idx` = 3 AND `entry` = 262684 AND ABS(`x` - (-5796.230)) < 0.05 AND ABS(`y` - (-1278.830)) < 0.05 AND ABS(`z` - (-6.546)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 23
  WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 21 AND `idx` = 2 AND `entry` = 262684 AND ABS(`x` - (-5800.580)) < 0.05 AND ABS(`y` - (-1274.040)) < 0.05 AND ABS(`z` - (-6.407)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 23
  WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 21 AND `idx` = 1 AND `entry` = 262684 AND ABS(`x` - (-5802.360)) < 0.05 AND ABS(`y` - (-1281.980)) < 0.05 AND ABS(`z` - (-7.069)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 23
  WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 21 AND `idx` = 0 AND `entry` = 262684 AND ABS(`x` - (-5810.070)) < 0.05 AND ABS(`y` - (-1282.520)) < 0.05 AND ABS(`z` - (-7.084)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 21
  WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 19 AND `idx` = 1 AND `entry` = 262027 AND ABS(`x` - (-5808.870)) < 0.05 AND ABS(`y` - (-1203.000)) < 0.05 AND ABS(`z` - (-5.955)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 21
  WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 19 AND `idx` = 0 AND `entry` = 262027 AND ABS(`x` - (-5817.940)) < 0.05 AND ABS(`y` - (-1199.130)) < 0.05 AND ABS(`z` - (-4.994)) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 20
  WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 18 AND `idx` = 0 AND `entry` = 262027 AND ABS(`x` - (-5798.700)) < 0.05 AND ABS(`y` - (-1191.080)) < 0.05 AND ABS(`z` - (-6.053)) < 0.05 AND `role` = 'pack';
-- leg 1 steps from seq 18 on: +2, highest first (seq 18 also takes the fix4 point -5808 -1192 -5.55)
UPDATE `ai_dungeon_step` SET `seq` = 31
  WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 29 AND `kind` = 'boss' AND `entry` = 261813 AND ABS(`x` - (-5908.770)) < 0.05 AND ABS(`y` - (-1192.190)) < 0.05 AND ABS(`z` - 6.796) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '';
UPDATE `ai_dungeon_step` SET `seq` = 30
  WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 28 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (-5892.140)) < 0.05 AND ABS(`y` - (-1135.830)) < 0.05 AND ABS(`z` - 8.390) < 0.05 AND ABS(`radius` - 17.500) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '279811';
UPDATE `ai_dungeon_step` SET `seq` = 29
  WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 27 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (-5867.300)) < 0.05 AND ABS(`y` - (-1145.260)) < 0.05 AND ABS(`z` - 4.370) < 0.05 AND ABS(`radius` - 10.700) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '261771';
UPDATE `ai_dungeon_step` SET `seq` = 28
  WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 26 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (-5859.220)) < 0.05 AND ABS(`y` - (-1109.490)) < 0.05 AND ABS(`z` - 10.150) < 0.05 AND ABS(`radius` - 15.300) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '253215';
UPDATE `ai_dungeon_step` SET `seq` = 27
  WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 25 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (-5847.950)) < 0.05 AND ABS(`y` - (-1226.730)) < 0.05 AND ABS(`z` - (-6.850)) < 0.05 AND ABS(`radius` - 15.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '261773,261781';
UPDATE `ai_dungeon_step` SET `seq` = 26
  WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 24 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (-5834.010)) < 0.05 AND ABS(`y` - (-1202.680)) < 0.05 AND ABS(`z` - (-4.390)) < 0.05 AND ABS(`radius` - 10.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '262027';
UPDATE `ai_dungeon_step` SET `seq` = 25
  WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 23 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (-5833.190)) < 0.05 AND ABS(`y` - (-1216.070)) < 0.05 AND ABS(`z` - (-5.030)) < 0.05 AND ABS(`radius` - 10.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '261779';
UPDATE `ai_dungeon_step` SET `seq` = 24
  WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 22 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (-5819.800)) < 0.05 AND ABS(`y` - (-1182.020)) < 0.05 AND ABS(`z` - (-3.180)) < 0.05 AND ABS(`radius` - 10.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '261750';
UPDATE `ai_dungeon_step` SET `seq` = 23
  WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 21 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (-5802.310)) < 0.05 AND ABS(`y` - (-1279.340)) < 0.05 AND ABS(`z` - (-6.780)) < 0.05 AND ABS(`radius` - 18.400) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 16785408 AND `timeout_s` = 0 AND `entries` = '262684';
UPDATE `ai_dungeon_step` SET `seq` = 22
  WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 20 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (-5812.250)) < 0.05 AND ABS(`y` - (-1255.000)) < 0.05 AND ABS(`z` - (-6.300)) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '';
UPDATE `ai_dungeon_step` SET `seq` = 21
  WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 19 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (-5813.410)) < 0.05 AND ABS(`y` - (-1201.070)) < 0.05 AND ABS(`z` - (-5.470)) < 0.05 AND ABS(`radius` - 15.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '262027';
-- seq 18 -> 19 (old row point)
UPDATE `ai_dungeon_step` SET `seq` = 20, `x` = -5808.000, `y` = -1192.000, `z` = -5.550
  WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 18 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (-5798.700)) < 0.05 AND ABS(`y` - (-1191.080)) < 0.05 AND ABS(`z` - (-6.050)) < 0.05 AND ABS(`radius` - 10.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '262027';
-- seq 18 -> 19 (row point already moved by fix4)
UPDATE `ai_dungeon_step` SET `seq` = 20, `x` = -5808.000, `y` = -1192.000, `z` = -5.550
  WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 18 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (-5808.000)) < 0.05 AND ABS(`y` - (-1192.000)) < 0.05 AND ABS(`z` - (-5.550)) < 0.05 AND ABS(`radius` - 10.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '262027';
-- the new dry approach move at seq 18 (no-op where the key exists)
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`) VALUES
('the_shapers_terrace', 1, 18, 'move', 0, -5783.000, -1245.000, -6.000, 0.000, 0, 0, 0, 0, '', 'via: dry way round the tar pool (step 96; the straight way to the pull group 14 pack crosses it)'),
('the_shapers_terrace', 1, 19, 'move', 0, -5788.000, -1196.000, -5.990, 0.000, 0, 0, 0, 0, '', 'via: dry approach to the pull group 14 pack from the south-east (step 97)')
ON DUPLICATE KEY UPDATE `seq` = `seq`;
COMMIT;
