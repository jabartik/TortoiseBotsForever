-- TortoiseBotsForever: Gnomeregan after its regression run on core 0.1.43 (#1265)
-- The pulls of steps 151 and 153 (leg 3 seq 29 and 31) are plain pulls again (flags 8192 to 0): their stand cannot see
-- the packs, and the first point with sight is further off than the run allows, so the run paused. 180 steps, unchanged.
--
-- PROVEN (live segment, not a full run): steps 148-156, two of two tries, no death and no pause (389 s and 365 s).
-- NOT PROVEN: a full run with these rows; the three deaths the regression run had at step 163 are not addressed.
-- Guards carry kind, entry, coordinates, radius, flags and entries (ABS(col - v) < 0.05, never = on FLOAT); both rows
-- change only when both old rows are there, so a second run changes nothing. One transaction; never edit once applied.
START TRANSACTION;
SET @a := (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'gnomeregan' AND `leg` = 3 AND `seq` = 29 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (-675.001)) < 0.05 AND ABS(`y` - (540.525)) < 0.05 AND ABS(`z` - (-285.841)) < 0.05 AND ABS(`radius` - 8.000) < 0.05 AND `flags` = 8192 AND `entries` = '6234,6212');
SET @b := (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'gnomeregan' AND `leg` = 3 AND `seq` = 31 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (-704.343)) < 0.05 AND ABS(`y` - (548.204)) < 0.05 AND ABS(`z` - (-295.109)) < 0.05 AND ABS(`radius` - 8.000) < 0.05 AND `flags` = 8192 AND `entries` = '6234,6212');
UPDATE `ai_dungeon_step` SET `flags` = 0
  WHERE `plan` = 'gnomeregan' AND `leg` = 3 AND `seq` = 29 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (-675.001)) < 0.05 AND ABS(`y` - (540.525)) < 0.05 AND ABS(`z` - (-285.841)) < 0.05 AND ABS(`radius` - 8.000) < 0.05 AND `flags` = 8192 AND `entries` = '6234,6212' AND @a = 1 AND @b = 1;
UPDATE `ai_dungeon_step` SET `flags` = 0
  WHERE `plan` = 'gnomeregan' AND `leg` = 3 AND `seq` = 31 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (-704.343)) < 0.05 AND ABS(`y` - (548.204)) < 0.05 AND ABS(`z` - (-295.109)) < 0.05 AND ABS(`radius` - 8.000) < 0.05 AND `flags` = 8192 AND `entries` = '6234,6212' AND @a = 1 AND @b = 1;
COMMIT;
