-- Scholomance: the leg 4 ghoul corridor pack of step 434 and the leg 9 route point of step 629 (TBF #1265).
--
-- Scout scholoscout-d-1220-0057 step 434 (leg 4, Jandice room, z 95.9): five deaths, tank first, to Risen Aberration
-- 10485 and Diseased Ghoul 10495 at 250 123 and 233 118; "nearest of its units left: 10485 16.9 yd".  Leg 4 seq 51
-- (237.31 123.6, radius 5.0, two 10485) and seq 52 (233.83 115.83, four ghouls) stand 5.9 yd apart (10485 at
-- 240.527 121.551 against 10481 at 235.489 118.388): pulling seq 51 always drags the seq 52 pack in, six ghouls in
-- one fight that the plan sees as two.  Seq 51 is now the one pull of all six (same stand, radius 5.0 -> 12.5,
-- entries 10485,10495,10481) and the four seq 52 unit rows move to it (idx 2-5); the radius holds exactly these six
-- spawns (the nearest other ghoul, 10495 at 251.924 121.055, is 14.8 yd off).  Seq 52 stays as a row that pulls
-- nothing once the six are dead (the pattern of 2026_12_20_02: later rows keep their place, their units move).
--
-- Scout scholoscout-e-1220-0233 step 629 (leg 9 seq 2, move 182.616 -8.443 z 83.114): 'stall:partial: 9 partial
-- routes toward 182.6 -8.4 83.1', skip refused (the point is off its floor).  The floor there is z 75.6 (a flat
-- corridor from 176.7 -57.9 up to y 2, then the ramp to z 86.9 at 182.9 16.3): forever path-check, map 289, server
-- filter: leg 9 seq 1 (181.98 -57.87 75.48) -> 182.616 -8.443 83.114 is partial (the goal snaps to z 75.6),
-- -> 182.616 -8.443 75.600 is complete, 2 corners, 49.4 yd; 182.616 -8.443 75.600 -> leg 9 seq 3 (182.933 16.267
-- 86.873) is complete, 2 corners, 29.0 yd.  Leg 9 seq 2 z 83.114 -> 75.600.
--
-- Step 625 (Sxmag killed by a Diseased Ghoul at 186.7 -38.2 89.0) needs no row: that point is 26.4 yd from the
-- nearest 10495 spawn and leg 8 seq 67 covers its own two units.
-- Idempotent: every UPDATE matches the old values (coordinates with ABS(x - v) < 0.05) and a second run writes nothing.
-- scholomance: map 289, 11 legs, 664 steps, 129 pull groups, 377 unit rows
START TRANSACTION;
UPDATE `ai_dungeon_step` SET `radius` = 12.500, `entries` = '10485,10495,10481'
  WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 51 AND `kind` = 'pull' AND `entry` = 0
    AND ABS(`x` - 237.310) < 0.05 AND ABS(`y` - 123.600) < 0.05 AND ABS(`z` - 95.910) < 0.05
    AND ABS(`radius` - 5.000) < 0.05 AND `entries` = '10485';
UPDATE `ai_dungeon_step_unit` SET `seq` = 51, `idx` = 2
  WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 52 AND `idx` = 0 AND `entry` = 10495
    AND ABS(`x` - 231.767) < 0.05 AND ABS(`y` - 112.516) < 0.05 AND ABS(`z` - 95.906) < 0.05;
UPDATE `ai_dungeon_step_unit` SET `seq` = 51, `idx` = 3
  WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 52 AND `idx` = 1 AND `entry` = 10485
    AND ABS(`x` - 239.553) < 0.05 AND ABS(`y` - 114.415) < 0.05 AND ABS(`z` - 95.823) < 0.05;
UPDATE `ai_dungeon_step_unit` SET `seq` = 51, `idx` = 4
  WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 52 AND `idx` = 2 AND `entry` = 10481
    AND ABS(`x` - 235.489) < 0.05 AND ABS(`y` - 118.388) < 0.05 AND ABS(`z` - 95.906) < 0.05;
UPDATE `ai_dungeon_step_unit` SET `seq` = 51, `idx` = 5
  WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 52 AND `idx` = 3 AND `entry` = 10485
    AND ABS(`x` - 229.745) < 0.05 AND ABS(`y` - 118.932) < 0.05 AND ABS(`z` - 95.906) < 0.05;
UPDATE `ai_dungeon_step` SET `z` = 75.600
  WHERE `plan` = 'scholomance' AND `leg` = 9 AND `seq` = 2 AND `kind` = 'move' AND `entry` = 0
    AND ABS(`x` - 182.616) < 0.05 AND ABS(`y` - -8.443) < 0.05 AND ABS(`z` - 83.114) < 0.05;
COMMIT;
