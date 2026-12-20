-- scholomance: map 289, 11 legs, 663 steps, 129 pull groups, 377 unit rows
-- Scholomance leg 0 (TBF #1265, scout scholoscout-a2-1220-0117 steps 71 and 74; the scout box ran the pre-fold numbering, so
-- its seq 73/76 are seq 76/79 here). Cause: the Necrofiend patrollers (11551: spawns 20048469 and 20091420, lanes
-- 800484690 and 800914200) loop the whole ghoul room (x 184-216, y 69-102, z 104), so for 97-106 s one of them stayed within
-- 30 yd of the way of the group 33 pull (seq 76) and the stand pull paused ("patrol pull: patrol 11551 stayed within 30.0 yd
-- of the pull's way"). The scout skipped that step, and the groups 34-35 pull (seq 79) then met the live group 33 pack plus
-- the patrol at its landing: wipe, "approach skip: live hostiles hold the landing".
-- Fix: the patrol pull (hall fight point seq 80, stand seq 81, pull seq 82) moves in front of group 33: seq 74-76. Group 33
-- (the move, stand and pull rows seq 74-76) and groups 34-35 (seq 77-79) shift +3 to seq 77-82. Unit rows follow their pull
-- row (patrol 2 rows to seq 76, group 33 6 rows to seq 79, groups 34-35 7 rows to seq 82). No row is added or removed.
-- Counts: 663 steps, 129 pull groups, 377 unit rows unchanged. Order: patrol, group 33, groups 34-35.
-- Guards carry every column of each old row (coordinates and radius with ABS(col - v) < 0.05) plus one precondition (the
-- seq 82 row is still the 11551 pull), so a second run matches nothing. One transaction; never edit once applied.
START TRANSACTION;
SET @s7174 = (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 82 AND `kind` = 'pull' AND `entries` = '11551' AND ABS(`x` - 201.770) < 0.05 AND ABS(`y` - 96.024) < 0.05);
-- phase 1: the Necrofiend patrol block (seq 80-82) to the spare seq 980-982
UPDATE `ai_dungeon_step` SET `seq` = 982
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 82 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - 201.770) < 0.05 AND ABS(`y` - 96.024) < 0.05 AND ABS(`z` - 104.244) < 0.05 AND ABS(`radius` - 5.000) < 0.05 AND `item` = 0 AND `param` = 30 AND `flags` = 67117056 AND `timeout_s` = 0 AND `entries` = '11551' AND `door` = 0 AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND @s7174 = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 982
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 82 AND `idx` = 0 AND `entry` = 11551 AND ABS(`x` - 209.233) < 0.05 AND ABS(`y` - 73.282) < 0.05 AND ABS(`z` - 104.798) < 0.05 AND `role` = 'pack' AND @s7174 = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 982
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 82 AND `idx` = 1 AND `entry` = 11551 AND ABS(`x` - 210.082) < 0.05 AND ABS(`y` - 82.179) < 0.05 AND ABS(`z` - 104.244) < 0.05 AND `role` = 'pack' AND @s7174 = 1;
UPDATE `ai_dungeon_step` SET `seq` = 981
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 81 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - 200.000) < 0.05 AND ABS(`y` - 121.500) < 0.05 AND ABS(`z` - 109.800) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '' AND `door` = 0 AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND @s7174 = 1;
UPDATE `ai_dungeon_step` SET `seq` = 980
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 80 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - 205.000) < 0.05 AND ABS(`y` - 143.000) < 0.05 AND ABS(`z` - 109.750) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '' AND `door` = 0 AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND @s7174 = 1;
-- phase 2: the group 33 and groups 34-35 blocks (seq 74-79) +3, highest first
UPDATE `ai_dungeon_step` SET `seq` = 82
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 79 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - 218.541) < 0.05 AND ABS(`y` - 99.641) < 0.05 AND ABS(`z` - 104.798) < 0.05 AND ABS(`radius` - 6.000) < 0.05 AND `item` = 0 AND `param` = 30 AND `flags` = 67117056 AND `timeout_s` = 0 AND `entries` = '10485,10481,10495' AND `door` = 0 AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND @s7174 = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 82
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 79 AND `idx` = 0 AND `entry` = 10485 AND ABS(`x` - 214.574) < 0.05 AND ABS(`y` - 101.917) < 0.05 AND ABS(`z` - 104.798) < 0.05 AND `role` = 'pack' AND @s7174 = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 82
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 79 AND `idx` = 1 AND `entry` = 10485 AND ABS(`x` - 217.536) < 0.05 AND ABS(`y` - 99.413) < 0.05 AND ABS(`z` - 104.798) < 0.05 AND `role` = 'pack' AND @s7174 = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 82
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 79 AND `idx` = 2 AND `entry` = 10485 AND ABS(`x` - 216.722) < 0.05 AND ABS(`y` - 96.579) < 0.05 AND ABS(`z` - 104.798) < 0.05 AND `role` = 'pack' AND @s7174 = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 82
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 79 AND `idx` = 3 AND `entry` = 10485 AND ABS(`x` - 221.917) < 0.05 AND ABS(`y` - 96.405) < 0.05 AND ABS(`z` - 104.798) < 0.05 AND `role` = 'pack' AND @s7174 = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 82
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 79 AND `idx` = 4 AND `entry` = 10481 AND ABS(`x` - 221.917) < 0.05 AND ABS(`y` - 96.405) < 0.05 AND ABS(`z` - 104.798) < 0.05 AND `role` = 'pack' AND @s7174 = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 82
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 79 AND `idx` = 5 AND `entry` = 10481 AND ABS(`x` - 221.956) < 0.05 AND ABS(`y` - 103.890) < 0.05 AND ABS(`z` - 104.798) < 0.05 AND `role` = 'pack' AND @s7174 = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 82
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 79 AND `idx` = 6 AND `entry` = 10495 AND ABS(`x` - 221.956) < 0.05 AND ABS(`y` - 103.890) < 0.05 AND ABS(`z` - 104.798) < 0.05 AND `role` = 'pack' AND @s7174 = 1;
UPDATE `ai_dungeon_step` SET `seq` = 81
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 78 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - 199.700) < 0.05 AND ABS(`y` - 124.900) < 0.05 AND ABS(`z` - 109.800) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '' AND `door` = 0 AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND @s7174 = 1;
UPDATE `ai_dungeon_step` SET `seq` = 80
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 77 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - 205.000) < 0.05 AND ABS(`y` - 143.000) < 0.05 AND ABS(`z` - 109.750) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '' AND `door` = 0 AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND @s7174 = 1;
UPDATE `ai_dungeon_step` SET `seq` = 79
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 76 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - 200.730) < 0.05 AND ABS(`y` - 97.840) < 0.05 AND ABS(`z` - 104.590) < 0.05 AND ABS(`radius` - 6.100) < 0.05 AND `item` = 0 AND `param` = 30 AND `flags` = 67117056 AND `timeout_s` = 0 AND `entries` = '10495,10485,10481' AND `door` = 0 AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND @s7174 = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 79
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 76 AND `idx` = 0 AND `entry` = 10495 AND ABS(`x` - 204.405) < 0.05 AND ABS(`y` - 98.977) < 0.05 AND ABS(`z` - 104.715) < 0.05 AND `role` = 'pack' AND @s7174 = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 79
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 76 AND `idx` = 1 AND `entry` = 10485 AND ABS(`x` - 203.038) < 0.05 AND ABS(`y` - 98.699) < 0.05 AND ABS(`z` - 104.798) < 0.05 AND `role` = 'pack' AND @s7174 = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 79
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 76 AND `idx` = 2 AND `entry` = 10485 AND ABS(`x` - 199.187) < 0.05 AND ABS(`y` - 103.225) < 0.05 AND ABS(`z` - 104.715) < 0.05 AND `role` = 'pack' AND @s7174 = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 79
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 76 AND `idx` = 3 AND `entry` = 10485 AND ABS(`x` - 204.370) < 0.05 AND ABS(`y` - 92.501) < 0.05 AND ABS(`z` - 104.327) < 0.05 AND `role` = 'pack' AND @s7174 = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 79
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 76 AND `idx` = 4 AND `entry` = 10495 AND ABS(`x` - 197.118) < 0.05 AND ABS(`y` - 98.082) < 0.05 AND ABS(`z` - 104.798) < 0.05 AND `role` = 'pack' AND @s7174 = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 79
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 76 AND `idx` = 5 AND `entry` = 10481 AND ABS(`x` - 198.013) < 0.05 AND ABS(`y` - 94.148) < 0.05 AND ABS(`z` - 104.244) < 0.05 AND `role` = 'pack' AND @s7174 = 1;
UPDATE `ai_dungeon_step` SET `seq` = 78
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 75 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - 199.700) < 0.05 AND ABS(`y` - 124.900) < 0.05 AND ABS(`z` - 109.800) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '' AND `door` = 0 AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND @s7174 = 1;
UPDATE `ai_dungeon_step` SET `seq` = 77
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 74 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - 205.000) < 0.05 AND ABS(`y` - 143.000) < 0.05 AND ABS(`z` - 109.750) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '' AND `door` = 0 AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND @s7174 = 1;
-- phase 3: the patrol block lands on seq 74-76 (the move to the hall fight point, the stand, the pull)
UPDATE `ai_dungeon_step` SET `seq` = 74
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 980 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - 205.000) < 0.05 AND ABS(`y` - 143.000) < 0.05 AND ABS(`z` - 109.750) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '' AND `door` = 0 AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND @s7174 = 1;
UPDATE `ai_dungeon_step` SET `seq` = 75
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 981 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - 200.000) < 0.05 AND ABS(`y` - 121.500) < 0.05 AND ABS(`z` - 109.800) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '' AND `door` = 0 AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND @s7174 = 1;
UPDATE `ai_dungeon_step` SET `seq` = 76, `comment` = 'pull the Necrofiend patrollers 20048469 and 20091420 FIRST (scholoscout-a2-1220-0117 step 71: patrol 11551 stayed within 30 yd of the group 33 pull''s way for 97-106 s; the skipped group then held the landing of the next pull); stand pull from seq 75, fought back at the hall F 205.0 143.0 (r26); groups 33-35 follow'
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 982 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - 201.770) < 0.05 AND ABS(`y` - 96.024) < 0.05 AND ABS(`z` - 104.244) < 0.05 AND ABS(`radius` - 5.000) < 0.05 AND `item` = 0 AND `param` = 30 AND `flags` = 67117056 AND `timeout_s` = 0 AND `entries` = '11551' AND `door` = 0 AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND @s7174 = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 76
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 982 AND `idx` = 0 AND `entry` = 11551 AND ABS(`x` - 209.233) < 0.05 AND ABS(`y` - 73.282) < 0.05 AND ABS(`z` - 104.798) < 0.05 AND `role` = 'pack' AND @s7174 = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 76
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 982 AND `idx` = 1 AND `entry` = 11551 AND ABS(`x` - 210.082) < 0.05 AND ABS(`y` - 82.179) < 0.05 AND ABS(`z` - 104.244) < 0.05 AND `role` = 'pack' AND @s7174 = 1;
COMMIT;
