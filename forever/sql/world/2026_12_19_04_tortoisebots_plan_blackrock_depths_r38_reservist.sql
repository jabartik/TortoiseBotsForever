-- blackrock_depths: map 230, 10 legs, 932 steps, 248 pull groups, 934 unit rows
-- Blackrock Depths leg 8 (TBF #1265): round 37 both copies paused at the group 17 Flame Keeper torch loot row
-- (step 839, leg 8 seq 57, 9956 at 1382.000 -528.688): "blocked by nearby hostiles (live hostile: 8901 15.9 yd from
-- the body)". The live Anvilrage Reservist is the group 18 pack's spawn 20053332 at 1396.370 -521.767 -91.928,
-- 15.95 yd from the loot point; its five pack mates stand 16-21 yd away and are all pulled with it.
-- The group 18 pull (old seq 60, six 8901 unit rows) moves to seq 57 just before the loot row, now pulled from the
-- loot point (1382.000 -528.690, radius 22 covers every one of its six spawns); the old seq 57 loot, 58 stand and 59
-- open follow at seq 58-60, and the old seq 60's six unit rows move with the pull. No row is added or removed.
-- Guards compare coordinates with ABS(x - v) < 0.05, never =, on every row touched (steps and units). Idempotent: on the
-- AFTER state no guard matches. One transaction; never edit once applied.
START TRANSACTION;
-- group 18's six 8901 unit rows: old seq 60 -> new seq 57
UPDATE `ai_dungeon_step_unit` SET `seq` = 57
  WHERE `plan` = 'blackrock_depths' AND `leg` = 8 AND `seq` = 60 AND `idx` = 0 AND `entry` = 8901
    AND ABS(`x` - 1396.370) < 0.05 AND ABS(`y` - (-521.767)) < 0.05 AND ABS(`z` - (-91.928)) < 0.05;
UPDATE `ai_dungeon_step_unit` SET `seq` = 57
  WHERE `plan` = 'blackrock_depths' AND `leg` = 8 AND `seq` = 60 AND `idx` = 1 AND `entry` = 8901
    AND ABS(`x` - 1399.430) < 0.05 AND ABS(`y` - (-519.463)) < 0.05 AND ABS(`z` - (-91.928)) < 0.05;
UPDATE `ai_dungeon_step_unit` SET `seq` = 57
  WHERE `plan` = 'blackrock_depths' AND `leg` = 8 AND `seq` = 60 AND `idx` = 2 AND `entry` = 8901
    AND ABS(`x` - 1399.030) < 0.05 AND ABS(`y` - (-524.913)) < 0.05 AND ABS(`z` - (-91.928)) < 0.05;
UPDATE `ai_dungeon_step_unit` SET `seq` = 57
  WHERE `plan` = 'blackrock_depths' AND `leg` = 8 AND `seq` = 60 AND `idx` = 3 AND `entry` = 8901
    AND ABS(`x` - 1395.900) < 0.05 AND ABS(`y` - (-537.116)) < 0.05 AND ABS(`z` - (-91.930)) < 0.05;
UPDATE `ai_dungeon_step_unit` SET `seq` = 57
  WHERE `plan` = 'blackrock_depths' AND `leg` = 8 AND `seq` = 60 AND `idx` = 4 AND `entry` = 8901
    AND ABS(`x` - 1400.040) < 0.05 AND ABS(`y` - (-537.496)) < 0.05 AND ABS(`z` - (-91.931)) < 0.05;
UPDATE `ai_dungeon_step_unit` SET `seq` = 57
  WHERE `plan` = 'blackrock_depths' AND `leg` = 8 AND `seq` = 60 AND `idx` = 5 AND `entry` = 8901
    AND ABS(`x` - 1398.600) < 0.05 AND ABS(`y` - (-541.890)) < 0.05 AND ABS(`z` - (-91.943)) < 0.05;
-- the group 18 pull (old seq 60) out to temp seq 900
UPDATE `ai_dungeon_step` SET `seq` = 900
  WHERE `plan` = 'blackrock_depths' AND `leg` = 8 AND `seq` = 60 AND `kind` = 'pull' AND `entries` = '8901'
    AND ABS(`x` - 1398.230) < 0.05 AND ABS(`y` - (-530.440)) < 0.05 AND ABS(`z` - (-91.930)) < 0.05;
-- old seq 59 open -> 60, old seq 58 stand -> 59, old seq 57 loot -> 58
UPDATE `ai_dungeon_step` SET `seq` = 60
  WHERE `plan` = 'blackrock_depths' AND `leg` = 8 AND `seq` = 59 AND `kind` = 'open' AND `entry` = 174744
    AND ABS(`x` - 1330.140) < 0.05 AND ABS(`y` - (-508.858)) < 0.05 AND ABS(`z` - (-88.871)) < 0.05;
UPDATE `ai_dungeon_step` SET `seq` = 59
  WHERE `plan` = 'blackrock_depths' AND `leg` = 8 AND `seq` = 58 AND `kind` = 'move'
    AND ABS(`x` - 1330.140) < 0.05 AND ABS(`y` - (-505.000)) < 0.05 AND ABS(`z` - (-91.940)) < 0.05;
UPDATE `ai_dungeon_step` SET `seq` = 58
  WHERE `plan` = 'blackrock_depths' AND `leg` = 8 AND `seq` = 57 AND `kind` = 'loot' AND `entry` = 9956 AND `item` = 11885
    AND ABS(`x` - 1382.000) < 0.05 AND ABS(`y` - (-528.688)) < 0.05 AND ABS(`z` - (-91.962)) < 0.05;
-- the group 18 pull at seq 900 -> seq 57, now from the loot point with a radius covering all six spawns
UPDATE `ai_dungeon_step` SET `seq` = 57, `x` = 1382.000, `y` = -528.690, `z` = -91.960, `radius` = 22.000,
  `comment` = 'pull group 18 (six 8901; 20053332 at 1396.370 -521.767 is 15.9 yd from the 9956 loot point) before the group 17 Flame Keeper torch loot (r38)'
  WHERE `plan` = 'blackrock_depths' AND `leg` = 8 AND `seq` = 900 AND `kind` = 'pull' AND `entries` = '8901'
    AND ABS(`x` - 1398.230) < 0.05 AND ABS(`y` - (-530.440)) < 0.05 AND ABS(`z` - (-91.930)) < 0.05;
COMMIT;
