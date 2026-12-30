-- scholomance: map 289, 11 legs, 751 steps, 151 pull groups, 416 unit rows
-- Scholomance step 103 (TBF #1265, full run 6, 2026-12-21): "stand pull: patroller 11551 0x0000000000000008 never came into
-- shot (28.5 yd) after 95 s [patrol wait 95 s (2 x lap 36 s)]". The Necrofiend pull (leg 0 seq 103, pull 11551 at
-- 201.770 96.024 104.244) stands on leg 0 seq 102 at 200.000 121.500 109.800, 27.6 yd from the lane 800914200 shot window
-- 203.4 94.1 and 27.8 yd from the lane 800484690 window 208.4 95.0: outside the stand's 26 yd shot.
-- Fix: the stand moves 2 yd toward the lanes to 200.000 119.500 109.800 on the same floor (tb los map 289, eye = floor + 1.5:
-- 203.4,94.1 los=1 d25.6; 208.4,95.0 los=1 d25.9; 201.77,96.02 los=1 d23.5; 200.28,102.16 los=1 d17.3; open floor, 2.0 yd
-- from the run-proven stand and near the party's stand footing). Leg 4 seq 42 is the same Necrofiend stand for the parallel
-- leg 4 seq 43 pull and moves with it. Pull rows 103 and 43 and their 11551 unit rows are untouched; no row is added or
-- removed. Guards compare the old coordinates with ABS(x - v) < 0.05; idempotent: a repeat run changes 0 rows.
START TRANSACTION;
UPDATE `ai_dungeon_step` SET `y` = 119.500,
  `comment` = 'pull the Necrofiends stand (200 119.5 sees 203.4 94.1 d25.6 and 208.4 95.0 d25.9, los=1; the old 200 121.5 was 27.6/27.8 yd, patroller 11551 never in shot, full run 6 pause)'
  WHERE `plan` = 'scholomance' AND `leg` IN (0, 4) AND `seq` IN (102, 42) AND `kind` = 'move'
    AND ABS(`x` - 200.000) < 0.05 AND ABS(`y` - 121.500) < 0.05 AND ABS(`z` - 109.800) < 0.05;
COMMIT;
