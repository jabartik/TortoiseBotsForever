-- lower_blackrock_spire: map 229, 8 legs, 428 steps, 119 pull groups, 364 unit rows
-- Lower Blackrock Spire, the three live fixes of run lbrsscout0-1222-1019 (TBF #1265) as one migration. Never edit once applied.
--  1. Leg 0 seq 2 (step 2): the groups 0+1 stand pull becomes a plain pull (flags 8192 -> 0), comment updated; the
--     point, entries and every other row stay. Patrol 9098 holds the step-off point (30 yd from the stand gate), so a
--     plain row waits for it at most 60 s and then pulls; patrol 9098 never leaves the stand pull clear.
--     PROVED LIVE in lbrsscout0-1222-1019 (and full1/full2 passed the same step as a plain pull after a resume).
--  2. Leg 0 seq 55 and 58 (steps 55 and 58): the ledge line 16 -576 29 -589 is set on both pull rows
--     (TortoiseBots.Run.LedgeHold = 1), no other column, step or unit row changes. DESIGN, NOT LIVE-PROVED: the live
--     retry at step 55 found the target already dead, so the line was not stressed against the caster stall.
--  3. Leg 0 seq 58 (step 58): entries become 9098 only, the unit row 9098 is kept (idx 2 -> 0) and the unit rows
--     9257 (idx 0) and 9097 (idx 1) are dropped; both stay in kill_first and assist 9098. 9257 is out of sight from
--     stand 57, and a stand pull pauses when any listed unit cannot be shot from the stand. PROVED LIVE in
--     lbrsscout0-1222-1019: the stand pull shot 9098, and 9098 + 9257 engaged and died.
-- Counts: 428 steps unchanged, 119 pull groups unchanged, unit rows 366 -> 364 (seq 58 loses two).
START TRANSACTION;

-- 1) Leg 0 seq 2: plain pull (flags 0). Expected ROW_COUNT: 1 (repeat: 0).
UPDATE `ai_dungeon_step` SET `flags` = 0,
  `comment` = 'pull groups 0 + 1: plain pull (patrol at 79 -287 never leaves the stand pull clear; group 1 would join)'
WHERE `plan` = 'lower_blackrock_spire' AND `leg` = 0 AND `seq` = 2 AND `kind` = 'pull' AND `flags` = 8192
  AND `entries` = '9097,9045,9098'
  AND ABS(`x` - 55.419) < 0.005 AND ABS(`y` - (-257.361)) < 0.005 AND ABS(`z` - 63.875) < 0.005
  AND `comment` = 'pull groups 0 + 1: stand pull from the ramp; group 1 stands 14.7 yd from group 0 and would join, so one pull';

-- 2) Leg 0 seq 55 and 58: ledge line. Expected ROW_COUNT: 1 each (repeat: 0).
UPDATE `ai_dungeon_step` SET `ledge` = '16 -576 29 -589'
WHERE `plan` = 'lower_blackrock_spire' AND `leg` = 0 AND `seq` = 55 AND `kind` = 'pull' AND `entries` = '9097'
  AND `flags` = 83894272
  AND ABS(`x` - 3.47) < 0.02 AND ABS(`y` - (-585.27)) < 0.02
  AND `ledge` IS NULL;

UPDATE `ai_dungeon_step` SET `ledge` = '16 -576 29 -589'
WHERE `plan` = 'lower_blackrock_spire' AND `leg` = 0 AND `seq` = 58 AND `kind` = 'pull' AND `entries` = '9257,9097,9098'
  AND `flags` = 83894272
  AND ABS(`x` - (-4.3)) < 0.02 AND ABS(`y` - (-582.4)) < 0.02
  AND `ledge` IS NULL;

-- 3) Leg 0 seq 58: entries 9098, unit rows 9257 and 9097 dropped, 9098 reindexed 2 -> 0.
-- Expected ROW_COUNT: 1 each (repeat: 0).
UPDATE `ai_dungeon_step` SET `entries` = '9098'
WHERE `plan` = 'lower_blackrock_spire' AND `leg` = 0 AND `seq` = 58 AND `kind` = 'pull'
  AND `entries` = '9257,9097,9098' AND `flags` = 83894272
  AND ABS(`x` - (-4.3)) < 0.02 AND ABS(`y` - (-582.4)) < 0.02
  AND `ledge` = '16 -576 29 -589';

DELETE FROM `ai_dungeon_step_unit`
WHERE `plan` = 'lower_blackrock_spire' AND `leg` = 0 AND `seq` = 58 AND `idx` = 0
  AND `entry` = 9257 AND ABS(`x` - (-8.24)) < 0.02;

DELETE FROM `ai_dungeon_step_unit`
WHERE `plan` = 'lower_blackrock_spire' AND `leg` = 0 AND `seq` = 58 AND `idx` = 1
  AND `entry` = 9097 AND ABS(`x` - (-1.89)) < 0.02;

UPDATE `ai_dungeon_step_unit` SET `idx` = 0
WHERE `plan` = 'lower_blackrock_spire' AND `leg` = 0 AND `seq` = 58 AND `idx` = 2
  AND `entry` = 9098 AND ABS(`x` - (-2.81)) < 0.02;

COMMIT;
