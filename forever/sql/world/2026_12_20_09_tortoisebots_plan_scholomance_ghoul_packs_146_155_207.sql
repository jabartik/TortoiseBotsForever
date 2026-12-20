-- Scholomance: the Diseased Ghoul packs under the walk routes (TBF #1265).
--
-- Scout scholoscout-c-1220-0057 wiped at step 155 after the ghoul room fight (10495/10481; run returned to 147),
-- lost the tank at step 146 on the replay to a 10495 at 268.7 84.6 110.0, and lost the healer at step 207 after
-- the step-206 fight to a 10495 at 171.9 71.1 104.7.  These are the under-planned ghoul packs:
--  * leg 0 seq 79 (pull group 33) and leg 2 seq 17 (pull group 15) have radius 6.1 and miss the 10481/10485/10495
--    spawns at 204.370 92.501 104.327 by 0.37 yd (6.47 yd away): they are never selected, so they survive leg 0 and
--    meet the leg 1 walk down into the ghoul room.  Radius 6.1 -> 7.0, and their unit rows move to the leg 0 row.
--  * the leg 2 ghoul-room pull groups 10-17 (seq 14-19) own ghoul spawns that leg 0 clears first: their unit rows
--    move to the matching leg 0 rows (seq 79, 84, 88, 90, 92, 94), so prekill and the plan order see them dead
--    before the leg 1 walk; leg 2 seq 15 10481 at 179.885 73.890 104.799 was 22.5 yd from its own 13.1 radius
--    (step-207 pack) and is now on leg 0 seq 94 (8.7 yd radius, 4.8 yd).
--  * the Jandice room (z 95.9) ghoul pulls miss pack members outside their radii: leg 4 seq 45 10495 at
--    256.015 136.885 (8.07 yd, radius 5.5; its centre 254.34 144.78 also cannot reach it without taking leg 4
--    seq 49 248.675 148.015 pack, which is 7.37 yd from the recentred 254.5 143.5 point), seq 52 10485 at
--    239.553 114.415 (5.9 > 5.6; 2026_12_20_08 moved it to seq 51, seq 52 is left alone), seq 53 10495/10485 at 241.468 89.064 / 239.970 100.049 (8.4 > 6.5), seq 55
--    10485 at 255.746 124.701 (5.89 > 5.8) and seq 59 10495 at 270.265 102.134 (7.5 > 7.0; the step-146 stray).
--    10481 at 248.675 148.015 95.906 has no unit row and no pull; it joins leg 4 seq 49 (entries 10485,10495,10481).
--
-- Re-applied on the plan after the live-chain fold (2026_12_20_00), the patrol-11551 shift (2026_12_20_03: the group 33 pull
-- is leg 0 seq 79 now, it was 76) and the step-434 fix (2026_12_20_08): the earlier 2026_12_20_02 version was undone by
-- the fold, which rewrites leg 0 wholesale.
-- scholomance: map 289, 11 legs, 663 steps, 129 pull groups, 378 unit rows
-- Idempotent: every UPDATE matches the old values (coordinates with ABS(x - v) < 0.05), the new unit row uses
-- INSERT IGNORE, and a second run writes nothing.  Counts after this file: 663 steps, 129 pull groups, 378 unit rows.
START TRANSACTION;
UPDATE `ai_dungeon_step` SET `radius` = 7.000
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 79 AND `kind` = 'pull' AND `entry` = 0
    AND ABS(`x` - 200.730) < 0.05 AND ABS(`y` - 97.840) < 0.05 AND ABS(`z` - 104.590) < 0.05
    AND ABS(`radius` - 6.100) < 0.05 AND `param` = 30 AND `flags` = 67117056 AND `entries` = '10495,10485,10481';
UPDATE `ai_dungeon_step` SET `x` = 254.500, `y` = 143.500, `radius` = 7.000
  WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 45 AND `kind` = 'pull' AND `entry` = 0
    AND ABS(`x` - 254.340) < 0.05 AND ABS(`y` - 144.780) < 0.05 AND ABS(`z` - 95.860) < 0.05
    AND ABS(`radius` - 5.500) < 0.05 AND `entries` = '10481,10495,10485';
UPDATE `ai_dungeon_step` SET `entries` = '10485,10495,10481'
  WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 49 AND `kind` = 'pull' AND `entry` = 0
    AND ABS(`x` - 243.440) < 0.05 AND ABS(`y` - 148.860) < 0.05 AND ABS(`z` - 95.860) < 0.05
    AND ABS(`radius` - 6.200) < 0.05 AND `entries` = '10485,10495';
UPDATE `ai_dungeon_step` SET `radius` = 8.500
  WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 53 AND `kind` = 'pull' AND `entry` = 0
    AND ABS(`x` - 234.480) < 0.05 AND ABS(`y` - 93.780) < 0.05 AND ABS(`z` - 95.870) < 0.05
    AND ABS(`radius` - 6.500) < 0.05 AND `entries` = '10481,10495,10485';
UPDATE `ai_dungeon_step` SET `radius` = 6.000
  WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 55 AND `kind` = 'pull' AND `entry` = 0
    AND ABS(`x` - 254.240) < 0.05 AND ABS(`y` - 119.010) < 0.05 AND ABS(`z` - 95.840) < 0.05
    AND ABS(`radius` - 5.800) < 0.05 AND `entries` = '10481,10485,10495';
UPDATE `ai_dungeon_step` SET `radius` = 7.600
  WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 59 AND `kind` = 'pull' AND `entry` = 0
    AND ABS(`x` - 272.100) < 0.05 AND ABS(`y` - 94.860) < 0.05 AND ABS(`z` - 95.870) < 0.05
    AND ABS(`radius` - 7.000) < 0.05 AND `entries` = '10485,10495,10481';
UPDATE `ai_dungeon_step_unit` SET `leg` = 0, `seq` = 94, `idx` = 5
  WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 14 AND `idx` = 0 AND `entry` = 10485
    AND ABS(`x` - 185.796) < 0.05 AND ABS(`y` - 74.222) < 0.05 AND ABS(`z` - 104.799) < 0.05;
UPDATE `ai_dungeon_step_unit` SET `leg` = 0, `seq` = 94, `idx` = 6
  WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 14 AND `idx` = 1 AND `entry` = 10485
    AND ABS(`x` - 185.034) < 0.05 AND ABS(`y` - 80.140) < 0.05 AND ABS(`z` - 104.799) < 0.05;
UPDATE `ai_dungeon_step_unit` SET `leg` = 0, `seq` = 94, `idx` = 7
  WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 14 AND `idx` = 2 AND `entry` = 10481
    AND ABS(`x` - 185.034) < 0.05 AND ABS(`y` - 80.140) < 0.05 AND ABS(`z` - 104.799) < 0.05;
UPDATE `ai_dungeon_step_unit` SET `leg` = 0, `seq` = 94, `idx` = 8
  WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 14 AND `idx` = 3 AND `entry` = 10495
    AND ABS(`x` - 179.885) < 0.05 AND ABS(`y` - 73.890) < 0.05 AND ABS(`z` - 104.799) < 0.05;
UPDATE `ai_dungeon_step_unit` SET `leg` = 0, `seq` = 92, `idx` = 6
  WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 15 AND `idx` = 0 AND `entry` = 10495
    AND ABS(`x` - 198.144) < 0.05 AND ABS(`y` - 73.889) < 0.05 AND ABS(`z` - 104.666) < 0.05;
UPDATE `ai_dungeon_step_unit` SET `leg` = 0, `seq` = 92, `idx` = 7
  WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 15 AND `idx` = 1 AND `entry` = 10495
    AND ABS(`x` - 195.230) < 0.05 AND ABS(`y` - 85.877) < 0.05 AND ABS(`z` - 104.327) < 0.05;
UPDATE `ai_dungeon_step_unit` SET `leg` = 0, `seq` = 92, `idx` = 8
  WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 15 AND `idx` = 2 AND `entry` = 10485
    AND ABS(`x` - 195.230) < 0.05 AND ABS(`y` - 85.877) < 0.05 AND ABS(`z` - 104.327) < 0.05;
UPDATE `ai_dungeon_step_unit` SET `leg` = 0, `seq` = 94, `idx` = 9
  WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 15 AND `idx` = 3 AND `entry` = 10481
    AND ABS(`x` - 179.885) < 0.05 AND ABS(`y` - 73.890) < 0.05 AND ABS(`z` - 104.799) < 0.05;
UPDATE `ai_dungeon_step_unit` SET `leg` = 0, `seq` = 92, `idx` = 9
  WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 15 AND `idx` = 4 AND `entry` = 10485
    AND ABS(`x` - 214.381) < 0.05 AND ABS(`y` - 76.233) < 0.05 AND ABS(`z` - 104.798) < 0.05;
UPDATE `ai_dungeon_step_unit` SET `leg` = 0, `seq` = 84, `idx` = 5
  WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 16 AND `idx` = 0 AND `entry` = 10481
    AND ABS(`x` - 211.762) < 0.05 AND ABS(`y` - 82.703) < 0.05 AND ABS(`z` - 104.327) < 0.05;
UPDATE `ai_dungeon_step_unit` SET `leg` = 0, `seq` = 84, `idx` = 6
  WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 16 AND `idx` = 1 AND `entry` = 10495
    AND ABS(`x` - 211.762) < 0.05 AND ABS(`y` - 82.703) < 0.05 AND ABS(`z` - 104.327) < 0.05;
UPDATE `ai_dungeon_step_unit` SET `leg` = 0, `seq` = 79, `idx` = 6
  WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 17 AND `idx` = 0 AND `entry` = 10481
    AND ABS(`x` - 204.370) < 0.05 AND ABS(`y` - 92.501) < 0.05 AND ABS(`z` - 104.327) < 0.05;
UPDATE `ai_dungeon_step_unit` SET `leg` = 0, `seq` = 79, `idx` = 7
  WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 17 AND `idx` = 1 AND `entry` = 10495
    AND ABS(`x` - 204.370) < 0.05 AND ABS(`y` - 92.501) < 0.05 AND ABS(`z` - 104.327) < 0.05;
UPDATE `ai_dungeon_step_unit` SET `leg` = 0, `seq` = 90, `idx` = 1
  WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 18 AND `idx` = 0 AND `entry` = 10485
    AND ABS(`x` - 185.168) < 0.05 AND ABS(`y` - 95.008) < 0.05 AND ABS(`z` - 104.799) < 0.05;
UPDATE `ai_dungeon_step_unit` SET `leg` = 0, `seq` = 88, `idx` = 4
  WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 19 AND `idx` = 0 AND `entry` = 10495
    AND ABS(`x` - 180.612) < 0.05 AND ABS(`y` - 100.176) < 0.05 AND ABS(`z` - 104.798) < 0.05;
INSERT IGNORE INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) VALUES
('scholomance', 4, 49, 2, 10481, 248.675, 148.015, 95.906, 'pack', '');
COMMIT;
