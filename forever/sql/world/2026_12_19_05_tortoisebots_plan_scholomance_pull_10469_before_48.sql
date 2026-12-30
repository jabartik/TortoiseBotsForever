-- scholomance: map 289, 11 legs, 663 steps, 131 pull groups, 377 unit rows
-- Scholomance leg 0 (TBF #1265): round 31 copy A paused at step 48 (leg 0 seq 48, the 10487 body
-- pull). The body pull scan refused: "10469 0x94 stands 18.3 yd from the way to the step-off point
-- 253.9 139.7 109.7 (its reach 15.5): pull it yourself". 10469 0x94 is spawn 20091333: static
-- (movetype 0, no path) at 235.725 141.804 109.728, 18.3 yd 2D from the step-off point 253.9 139.7,
-- 23.3 yd from the 258.133 135.467 stand; it is the first unit of the group 26 pull (seq 56).
-- Fix: leg 0 gets a new pull row at seq 48 (step 48): a stand pull of 10469 from the seq 47 stand
-- 258.133 135.467 110.073, no walk, fought back at the seq 46 corridor fight point 261.115 119.406
-- (flags 83894272 = StandPull + NoWalk + FightBack). The 10487 body pull gets its own copy of the
-- fight point and stand at seq 51-52 and moves from seq 48 to seq 53; seq 49 and 50 move to 54 and 55,
-- and every leg 0 row from seq 53 on shifts by +3 (seqs 49-50 stay free). 10469 leaves the group 26
-- entries and unit rows (group 26 keeps 10477 and 10498; its three rows reindex to idx 0-2).
-- Counts on the live chain: 660 -> 663 steps, 130 -> 131 pull groups, 377 unit rows unchanged.
-- Guards carry every column of each old row (coordinates and radius with ABS(col - v) < 0.05) so a replay on the
-- 640-row shipped chain matches nothing; new rows use ON DUPLICATE KEY UPDATE `seq` = `seq` so the
-- shipped chain is untouched and a second run is a no-op. One transaction; never edit once applied.
START TRANSACTION;
-- leg 0 steps from seq 53 on: +3, highest first
UPDATE `ai_dungeon_step` SET `seq` = 104
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 101 AND `kind` = 'boss' AND `entry` = 10505 AND ABS(`x` - 86.663) < 0.05 AND ABS(`y` - -1.960) < 0.05 AND ABS(`z` - 85.312) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 262144 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 103
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 100 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - 101.770) < 0.05 AND ABS(`y` - 5.390) < 0.05 AND ABS(`z` - 85.310) < 0.05 AND ABS(`radius` - 5.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '10469,10472' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 102
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 99 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - 120.000) < 0.05 AND ABS(`y` - 5.000) < 0.05 AND ABS(`z` - 85.349) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 101
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 98 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - 112.520) < 0.05 AND ABS(`y` - -6.000) < 0.05 AND ABS(`z` - 85.360) < 0.05 AND ABS(`radius` - 5.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '10477,10472' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 100
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 97 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - 115.269) < 0.05 AND ABS(`y` - 11.140) < 0.05 AND ABS(`z` - 85.256) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 99
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 96 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - 125.060) < 0.05 AND ABS(`y` - 3.800) < 0.05 AND ABS(`z` - 85.350) < 0.05 AND ABS(`radius` - 5.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '10472,10469' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 98
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 95 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - 121.316) < 0.05 AND ABS(`y` - -13.067) < 0.05 AND ABS(`z` - 85.229) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 97
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 94 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - 154.933) < 0.05 AND ABS(`y` - 4.533) < 0.05 AND ABS(`z` - 89.056) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 96
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 93 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - 173.867) < 0.05 AND ABS(`y` - 36.800) < 0.05 AND ABS(`z` - 88.756) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 95
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 92 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - 149.333) < 0.05 AND ABS(`y` - 64.000) < 0.05 AND ABS(`z` - 102.956) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 94
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 91 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - 182.500) < 0.05 AND ABS(`y` - 77.890) < 0.05 AND ABS(`z` - 104.780) < 0.05 AND ABS(`radius` - 8.700) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '10481,10485,10495' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 93
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 90 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - 174.619) < 0.05 AND ABS(`y` - 98.430) < 0.05 AND ABS(`z` - 104.756) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 92
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 89 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - 202.220) < 0.05 AND ABS(`y` - 76.480) < 0.05 AND ABS(`z` - 104.450) < 0.05 AND ABS(`radius` - 13.100) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '10485,10481,10495' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 91
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 88 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - 185.873) < 0.05 AND ABS(`y` - 91.199) < 0.05 AND ABS(`z` - 104.588) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 90
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 87 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - 187.090) < 0.05 AND ABS(`y` - 92.540) < 0.05 AND ABS(`z` - 104.770) < 0.05 AND ABS(`radius` - 5.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '10485' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 89
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 86 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - 170.667) < 0.05 AND ABS(`y` - 101.600) < 0.05 AND ABS(`z` - 104.756) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 88
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 85 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - 181.720) < 0.05 AND ABS(`y` - 98.060) < 0.05 AND ABS(`z` - 104.800) < 0.05 AND ABS(`radius` - 5.500) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '10495,10485' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 87
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 84 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - 200.484) < 0.05 AND ABS(`y` - 95.086) < 0.05 AND ABS(`z` - 104.691) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 86
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 83 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - 210.080) < 0.05 AND ABS(`y` - 82.180) < 0.05 AND ABS(`z` - 104.240) < 0.05 AND ABS(`radius` - 5.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '11551' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 85
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 82 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - 196.647) < 0.05 AND ABS(`y` - 95.614) < 0.05 AND ABS(`z` - 104.555) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 84
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 81 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - 217.930) < 0.05 AND ABS(`y` - 79.940) < 0.05 AND ABS(`z` - 104.770) < 0.05 AND ABS(`radius` - 12.500) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '10495,10481,10485' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 83
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 80 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - 226.133) < 0.05 AND ABS(`y` - 102.774) < 0.05 AND ABS(`z` - 106.156) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 82
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 79 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - 201.770) < 0.05 AND ABS(`y` - 96.024) < 0.05 AND ABS(`z` - 104.244) < 0.05 AND ABS(`radius` - 5.000) < 0.05 AND `item` = 0 AND `param` = 30 AND `flags` = 67117056 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '11551' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 81
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 78 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - 200.000) < 0.05 AND ABS(`y` - 121.500) < 0.05 AND ABS(`z` - 109.800) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 80
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 77 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - 205.000) < 0.05 AND ABS(`y` - 143.000) < 0.05 AND ABS(`z` - 109.750) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND `comment` = 'r26 fight point of the Necrofiend pull: the cleared hall stand, 41+ yd from both Necrofiend lanes (the tank roam of 20 yd ends on the hall floor)';
UPDATE `ai_dungeon_step` SET `seq` = 79
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 76 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - 218.541) < 0.05 AND ABS(`y` - 99.641) < 0.05 AND ABS(`z` - 104.798) < 0.05 AND ABS(`radius` - 6.000) < 0.05 AND `item` = 0 AND `param` = 30 AND `flags` = 67117056 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '10485,10481,10495' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 78
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 75 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - 199.700) < 0.05 AND ABS(`y` - 124.900) < 0.05 AND ABS(`z` - 109.800) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND `comment` = 'pull groups 34-35 stand (the seq 69 stand)';
UPDATE `ai_dungeon_step` SET `seq` = 77
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 74 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - 205.000) < 0.05 AND ABS(`y` - 143.000) < 0.05 AND ABS(`z` - 109.750) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND `comment` = 'r26 fight point of the groups 34+35 pull: the cleared hall stand, 41+ yd from both Necrofiend lanes, 40+ yd from groups 34-38';
UPDATE `ai_dungeon_step` SET `seq` = 76
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 73 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - 200.730) < 0.05 AND ABS(`y` - 97.840) < 0.05 AND ABS(`z` - 104.590) < 0.05 AND ABS(`radius` - 6.100) < 0.05 AND `item` = 0 AND `param` = 30 AND `flags` = 67117056 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '10495,10485,10481' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 75
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 72 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - 199.700) < 0.05 AND ABS(`y` - 124.900) < 0.05 AND ABS(`z` - 109.800) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 74
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 71 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - 205.000) < 0.05 AND ABS(`y` - 143.000) < 0.05 AND ABS(`z` - 109.750) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 73
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 70 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - 183.330) < 0.05 AND ABS(`y` - 115.030) < 0.05 AND ABS(`z` - 109.720) < 0.05 AND ABS(`radius` - 5.000) < 0.05 AND `item` = 0 AND `param` = 15 AND `flags` = 8320 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '10469,10477,10498' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 72
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 69 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - 189.300) < 0.05 AND ABS(`y` - 128.100) < 0.05 AND ABS(`z` - 109.750) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 71
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 68 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - 172.770) < 0.05 AND ABS(`y` - 132.880) < 0.05 AND ABS(`z` - 109.650) < 0.05 AND ABS(`radius` - 6.200) < 0.05 AND `item` = 0 AND `param` = 15 AND `flags` = 8320 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '10477,10487,10498,10469' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 70
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 67 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - 199.305) < 0.05 AND ABS(`y` - 129.775) < 0.05 AND ABS(`z` - 109.795) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 69
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 66 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - 183.616) < 0.05 AND ABS(`y` - 150.862) < 0.05 AND ABS(`z` - 109.618) < 0.05 AND ABS(`radius` - 4.000) < 0.05 AND `item` = 0 AND `param` = 12 AND `flags` = 16785408 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '10469' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 68
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 65 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - 205.000) < 0.05 AND ABS(`y` - 143.000) < 0.05 AND ABS(`z` - 109.750) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 67
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 64 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - 219.350) < 0.05 AND ABS(`y` - 122.530) < 0.05 AND ABS(`z` - 109.730) < 0.05 AND ABS(`radius` - 5.000) < 0.05 AND `item` = 0 AND `param` = 12 AND `flags` = 16785408 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '10477,10469' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 66
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 63 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - 205.000) < 0.05 AND ABS(`y` - 143.000) < 0.05 AND ABS(`z` - 109.750) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 65
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 62 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - 199.000) < 0.05 AND ABS(`y` - 147.000) < 0.05 AND ABS(`z` - 109.795) < 0.05 AND ABS(`radius` - 5.000) < 0.05 AND `item` = 0 AND `param` = 12 AND `flags` = 16785408 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '10487' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 64
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 61 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - 205.000) < 0.05 AND ABS(`y` - 143.000) < 0.05 AND ABS(`z` - 109.750) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 63
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 60 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - 213.266) < 0.05 AND ABS(`y` - 143.690) < 0.05 AND ABS(`z` - 109.723) < 0.05 AND ABS(`radius` - 12.000) < 0.05 AND `item` = 0 AND `param` = 12 AND `flags` = 8320 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '11551,10469,10477' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 62
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 59 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - 240.000) < 0.05 AND ABS(`y` - 148.000) < 0.05 AND ABS(`z` - 109.690) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 61
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 58 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - 241.210) < 0.05 AND ABS(`y` - 165.530) < 0.05 AND ABS(`z` - 109.740) < 0.05 AND ABS(`radius` - 5.000) < 0.05 AND `item` = 0 AND `param` = 30 AND `flags` = 8192 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '10477,10469' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 60
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 57 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - 259.834) < 0.05 AND ABS(`y` - 164.623) < 0.05 AND ABS(`z` - 109.848) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 59, `entries` = '10477,10498', `comment` = 'pull group 26 (10469 pulled at seq 48); stand pull from seq 58'
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 56 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - 232.440) < 0.05 AND ABS(`y` - 141.410) < 0.05 AND ABS(`z` - 109.720) < 0.05 AND ABS(`radius` - 5.000) < 0.05 AND `item` = 0 AND `param` = 30 AND `flags` = 8192 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '10469,10477,10498' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 58
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 55 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - 260.500) < 0.05 AND ABS(`y` - 140.000) < 0.05 AND ABS(`z` - 109.900) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 57
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 54 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - 259.830) < 0.05 AND ABS(`y` - 164.620) < 0.05 AND ABS(`z` - 109.850) < 0.05 AND ABS(`radius` - 5.000) < 0.05 AND `item` = 0 AND `param` = 30 AND `flags` = 8192 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '10487' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 56
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 53 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - 260.500) < 0.05 AND ABS(`y` - 140.000) < 0.05 AND ABS(`z` - 109.900) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND `comment` = 'pull group 24 stand';
-- leg 0 seq 50 -> 55, 49 -> 54, 48 -> 53
UPDATE `ai_dungeon_step` SET `seq` = 55
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 50 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - 275.088) < 0.05 AND ABS(`y` - 153.447) < 0.05 AND ABS(`z` - 109.868) < 0.05 AND ABS(`radius` - 5.000) < 0.05 AND `item` = 0 AND `param` = 30 AND `flags` = 8192 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '10477,10469,10498' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 54
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 49 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - 255.000) < 0.05 AND ABS(`y` - 140.000) < 0.05 AND ABS(`z` - 110.000) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `item` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
UPDATE `ai_dungeon_step` SET `seq` = 53, `comment` = 'pull the hall patroller 20048781 (10487, lane 800487810) body pull: stand pull from seq 52, fought back at 261.115 119.406 (after the 10469 pull at seq 48)'
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 48 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - 255.193) < 0.05 AND ABS(`y` - 154.582) < 0.05 AND ABS(`z` - 109.749) < 0.05 AND ABS(`radius` - 5.000) < 0.05 AND `item` = 0 AND `param` = 12 AND `flags` = 620765312 AND `timeout_s` = 0 AND `door` = 0 AND `entries` = '10487' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0;
-- new leg 0 seq 48 pull 10469, seq 51 fight point, seq 52 stand (no-ops where the shipped chain has these keys)
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`, `door`) VALUES
( 'scholomance', 0, 48, 'pull', 0, 235.725, 141.804, 109.728, 5.000, 0, 30, 83894272, 0, '10469', 'pull the hall Adept 20091333 (10469, static, 18.3 yd from the 10487 body-pull way) before the hall patroller; stand pull from seq 47, no walk, fought back at 261.115 119.406', 0),
( 'scholomance', 0, 51, 'move', 0, 261.115, 119.406, 109.971, 0.000, 0, 0, 0, 0, '', 'fight point for the 10487 body pull after the 10469 pull (the corridor point, seq 46)', 0),
( 'scholomance', 0, 52, 'move', 0, 258.133, 135.467, 110.073, 0.000, 0, 0, 0, 0, '', 'hall patroller stand for the body pull after the 10469 pull (the seq 47 stand)', 0)
ON DUPLICATE KEY UPDATE `seq` = `seq`;
-- leg 0 unit rows
UPDATE `ai_dungeon_step_unit` SET `seq` = 53
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 48 AND `idx` = 0 AND `entry` = 10487 AND ABS(`x` - 177.948) < 0.05 AND ABS(`y` - 152.809) < 0.05 AND ABS(`z` - 109.523) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 48
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 56 AND `idx` = 0 AND `entry` = 10469 AND ABS(`x` - 235.725) < 0.05 AND ABS(`y` - 141.804) < 0.05 AND ABS(`z` - 109.728) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 59, `idx` = 0
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 56 AND `idx` = 1 AND `entry` = 10477 AND ABS(`x` - 232.765) < 0.05 AND ABS(`y` - 140.263) < 0.05 AND ABS(`z` - 109.724) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 59, `idx` = 1
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 56 AND `idx` = 2 AND `entry` = 10498 AND ABS(`x` - 231.218) < 0.05 AND ABS(`y` - 143.303) < 0.05 AND ABS(`z` - 109.723) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 59, `idx` = 2
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 56 AND `idx` = 3 AND `entry` = 10477 AND ABS(`x` - 230.069) < 0.05 AND ABS(`y` - 140.256) < 0.05 AND ABS(`z` - 109.723) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 55
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 50 AND `idx` = 0 AND `entry` = 10477 AND ABS(`x` - 276.195) < 0.05 AND ABS(`y` - 150.866) < 0.05 AND ABS(`z` - 109.868) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 55
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 50 AND `idx` = 1 AND `entry` = 10469 AND ABS(`x` - 272.357) < 0.05 AND ABS(`y` - 155.600) < 0.05 AND ABS(`z` - 109.865) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 55
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 50 AND `idx` = 2 AND `entry` = 10498 AND ABS(`x` - 276.712) < 0.05 AND ABS(`y` - 153.875) < 0.05 AND ABS(`z` - 109.869) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 104
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 101 AND `idx` = 0 AND `entry` = 10505 AND ABS(`x` - 86.663) < 0.05 AND ABS(`y` - -1.960) < 0.05 AND ABS(`z` - 85.312) < 0.05 AND `role` = 'boss';
UPDATE `ai_dungeon_step_unit` SET `seq` = 103
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 100 AND `idx` = 1 AND `entry` = 10472 AND ABS(`x` - 101.082) < 0.05 AND ABS(`y` - 6.402) < 0.05 AND ABS(`z` - 85.312) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 103
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 100 AND `idx` = 0 AND `entry` = 10469 AND ABS(`x` - 102.454) < 0.05 AND ABS(`y` - 4.374) < 0.05 AND ABS(`z` - 85.312) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 101
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 98 AND `idx` = 2 AND `entry` = 10472 AND ABS(`x` - 113.736) < 0.05 AND ABS(`y` - -7.097) < 0.05 AND ABS(`z` - 85.312) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 101
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 98 AND `idx` = 1 AND `entry` = 10472 AND ABS(`x` - 110.892) < 0.05 AND ABS(`y` - -6.463) < 0.05 AND ABS(`z` - 85.312) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 101
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 98 AND `idx` = 0 AND `entry` = 10477 AND ABS(`x` - 112.921) < 0.05 AND ABS(`y` - -4.451) < 0.05 AND ABS(`z` - 85.460) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 99
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 96 AND `idx` = 2 AND `entry` = 10472 AND ABS(`x` - 126.473) < 0.05 AND ABS(`y` - 4.881) < 0.05 AND ABS(`z` - 85.312) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 99
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 96 AND `idx` = 1 AND `entry` = 10469 AND ABS(`x` - 123.306) < 0.05 AND ABS(`y` - 3.933) < 0.05 AND ABS(`z` - 85.312) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 99
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 96 AND `idx` = 0 AND `entry` = 10472 AND ABS(`x` - 125.396) < 0.05 AND ABS(`y` - 2.596) < 0.05 AND ABS(`z` - 85.438) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 94
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 91 AND `idx` = 4 AND `entry` = 10495 AND ABS(`x` - 185.796) < 0.05 AND ABS(`y` - 74.222) < 0.05 AND ABS(`z` - 104.799) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 94
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 91 AND `idx` = 3 AND `entry` = 10485 AND ABS(`x` - 179.885) < 0.05 AND ABS(`y` - 73.890) < 0.05 AND ABS(`z` - 104.799) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 94
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 91 AND `idx` = 2 AND `entry` = 10495 AND ABS(`x` - 185.034) < 0.05 AND ABS(`y` - 80.140) < 0.05 AND ABS(`z` - 104.799) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 94
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 91 AND `idx` = 1 AND `entry` = 10485 AND ABS(`x` - 181.214) < 0.05 AND ABS(`y` - 80.603) < 0.05 AND ABS(`z` - 104.799) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 94
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 91 AND `idx` = 0 AND `entry` = 10481 AND ABS(`x` - 179.384) < 0.05 AND ABS(`y` - 83.667) < 0.05 AND ABS(`z` - 104.800) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 92
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 89 AND `idx` = 5 AND `entry` = 10485 AND ABS(`x` - 214.380) < 0.05 AND ABS(`y` - 73.102) < 0.05 AND ABS(`z` - 104.798) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 92
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 89 AND `idx` = 4 AND `entry` = 10495 AND ABS(`x` - 204.191) < 0.05 AND ABS(`y` - 73.065) < 0.05 AND ABS(`z` - 104.798) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 92
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 89 AND `idx` = 3 AND `entry` = 10495 AND ABS(`x` - 203.869) < 0.05 AND ABS(`y` - 80.828) < 0.05 AND ABS(`z` - 104.327) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 92
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 89 AND `idx` = 2 AND `entry` = 10481 AND ABS(`x` - 198.144) < 0.05 AND ABS(`y` - 73.889) < 0.05 AND ABS(`z` - 104.666) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 92
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 89 AND `idx` = 1 AND `entry` = 10485 AND ABS(`x` - 198.144) < 0.05 AND ABS(`y` - 73.889) < 0.05 AND ABS(`z` - 104.666) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 92
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 89 AND `idx` = 0 AND `entry` = 10485 AND ABS(`x` - 197.559) < 0.05 AND ABS(`y` - 79.589) < 0.05 AND ABS(`z` - 104.327) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 90
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 87 AND `idx` = 0 AND `entry` = 10485 AND ABS(`x` - 187.086) < 0.05 AND ABS(`y` - 92.537) < 0.05 AND ABS(`z` - 104.767) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 88
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 85 AND `idx` = 3 AND `entry` = 10495 AND ABS(`x` - 180.356) < 0.05 AND ABS(`y` - 102.901) < 0.05 AND ABS(`z` - 104.798) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 88
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 85 AND `idx` = 2 AND `entry` = 10485 AND ABS(`x` - 179.126) < 0.05 AND ABS(`y` - 94.668) < 0.05 AND ABS(`z` - 104.800) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 88
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 85 AND `idx` = 1 AND `entry` = 10485 AND ABS(`x` - 185.926) < 0.05 AND ABS(`y` - 100.079) < 0.05 AND ABS(`z` - 104.798) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 88
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 85 AND `idx` = 0 AND `entry` = 10495 AND ABS(`x` - 182.377) < 0.05 AND ABS(`y` - 97.841) < 0.05 AND ABS(`z` - 104.799) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 86
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 83 AND `idx` = 0 AND `entry` = 11551 AND ABS(`x` - 210.082) < 0.05 AND ABS(`y` - 82.179) < 0.05 AND ABS(`z` - 104.244) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 84
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 81 AND `idx` = 4 AND `entry` = 10495 AND ABS(`x` - 220.372) < 0.05 AND ABS(`y` - 73.521) < 0.05 AND ABS(`z` - 104.798) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 84
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 81 AND `idx` = 3 AND `entry` = 10485 AND ABS(`x` - 215.633) < 0.05 AND ABS(`y` - 79.811) < 0.05 AND ABS(`z` - 104.798) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 84
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 81 AND `idx` = 2 AND `entry` = 10485 AND ABS(`x` - 211.762) < 0.05 AND ABS(`y` - 82.703) < 0.05 AND ABS(`z` - 104.327) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 84
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 81 AND `idx` = 1 AND `entry` = 10481 AND ABS(`x` - 222.002) < 0.05 AND ABS(`y` - 82.261) < 0.05 AND ABS(`z` - 104.798) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 84
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 81 AND `idx` = 0 AND `entry` = 10495 AND ABS(`x` - 215.996) < 0.05 AND ABS(`y` - 91.749) < 0.05 AND ABS(`z` - 104.798) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 82
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 79 AND `idx` = 1 AND `entry` = 11551 AND ABS(`x` - 210.082) < 0.05 AND ABS(`y` - 82.179) < 0.05 AND ABS(`z` - 104.244) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 82
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 79 AND `idx` = 0 AND `entry` = 11551 AND ABS(`x` - 209.233) < 0.05 AND ABS(`y` - 73.282) < 0.05 AND ABS(`z` - 104.798) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 79
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 76 AND `idx` = 6 AND `entry` = 10495 AND ABS(`x` - 221.956) < 0.05 AND ABS(`y` - 103.890) < 0.05 AND ABS(`z` - 104.798) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 79
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 76 AND `idx` = 5 AND `entry` = 10481 AND ABS(`x` - 221.956) < 0.05 AND ABS(`y` - 103.890) < 0.05 AND ABS(`z` - 104.798) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 79
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 76 AND `idx` = 4 AND `entry` = 10481 AND ABS(`x` - 221.917) < 0.05 AND ABS(`y` - 96.405) < 0.05 AND ABS(`z` - 104.798) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 79
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 76 AND `idx` = 3 AND `entry` = 10485 AND ABS(`x` - 221.917) < 0.05 AND ABS(`y` - 96.405) < 0.05 AND ABS(`z` - 104.798) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 79
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 76 AND `idx` = 2 AND `entry` = 10485 AND ABS(`x` - 216.722) < 0.05 AND ABS(`y` - 96.579) < 0.05 AND ABS(`z` - 104.798) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 79
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 76 AND `idx` = 1 AND `entry` = 10485 AND ABS(`x` - 217.536) < 0.05 AND ABS(`y` - 99.413) < 0.05 AND ABS(`z` - 104.798) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 79
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 76 AND `idx` = 0 AND `entry` = 10485 AND ABS(`x` - 214.574) < 0.05 AND ABS(`y` - 101.917) < 0.05 AND ABS(`z` - 104.798) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 76
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 73 AND `idx` = 5 AND `entry` = 10481 AND ABS(`x` - 198.013) < 0.05 AND ABS(`y` - 94.148) < 0.05 AND ABS(`z` - 104.244) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 76
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 73 AND `idx` = 4 AND `entry` = 10495 AND ABS(`x` - 197.118) < 0.05 AND ABS(`y` - 98.082) < 0.05 AND ABS(`z` - 104.798) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 76
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 73 AND `idx` = 3 AND `entry` = 10485 AND ABS(`x` - 204.370) < 0.05 AND ABS(`y` - 92.501) < 0.05 AND ABS(`z` - 104.327) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 76
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 73 AND `idx` = 2 AND `entry` = 10485 AND ABS(`x` - 199.187) < 0.05 AND ABS(`y` - 103.225) < 0.05 AND ABS(`z` - 104.715) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 76
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 73 AND `idx` = 1 AND `entry` = 10485 AND ABS(`x` - 203.038) < 0.05 AND ABS(`y` - 98.699) < 0.05 AND ABS(`z` - 104.798) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 76
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 73 AND `idx` = 0 AND `entry` = 10495 AND ABS(`x` - 204.405) < 0.05 AND ABS(`y` - 98.977) < 0.05 AND ABS(`z` - 104.715) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 73
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 70 AND `idx` = 4 AND `entry` = 10469 AND ABS(`x` - 175.234) < 0.05 AND ABS(`y` - 136.705) < 0.05 AND ABS(`z` - 109.637) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 73
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 70 AND `idx` = 2 AND `entry` = 10498 AND ABS(`x` - 183.815) < 0.05 AND ABS(`y` - 113.239) < 0.05 AND ABS(`z` - 109.723) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 73
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 70 AND `idx` = 1 AND `entry` = 10477 AND ABS(`x` - 181.724) < 0.05 AND ABS(`y` - 115.292) < 0.05 AND ABS(`z` - 109.723) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 73
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 70 AND `idx` = 0 AND `entry` = 10469 AND ABS(`x` - 184.448) < 0.05 AND ABS(`y` - 116.570) < 0.05 AND ABS(`z` - 109.723) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 71
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 68 AND `idx` = 3 AND `entry` = 10469 AND ABS(`x` - 171.380) < 0.05 AND ABS(`y` - 136.536) < 0.05 AND ABS(`z` - 109.638) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 71
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 68 AND `idx` = 2 AND `entry` = 10498 AND ABS(`x` - 170.960) < 0.05 AND ABS(`y` - 132.657) < 0.05 AND ABS(`z` - 109.667) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 71
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 68 AND `idx` = 1 AND `entry` = 10487 AND ABS(`x` - 173.160) < 0.05 AND ABS(`y` - 127.189) < 0.05 AND ABS(`z` - 109.709) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 71
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 68 AND `idx` = 0 AND `entry` = 10477 AND ABS(`x` - 175.234) < 0.05 AND ABS(`y` - 136.705) < 0.05 AND ABS(`z` - 109.637) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 69
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 66 AND `idx` = 0 AND `entry` = 10469 AND ABS(`x` - 183.616) < 0.05 AND ABS(`y` - 150.862) < 0.05 AND ABS(`z` - 109.618) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 67
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 64 AND `idx` = 2 AND `entry` = 10469 AND ABS(`x` - 221.687) < 0.05 AND ABS(`y` - 121.072) < 0.05 AND ABS(`z` - 109.723) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 67
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 64 AND `idx` = 1 AND `entry` = 10477 AND ABS(`x` - 221.318) < 0.05 AND ABS(`y` - 123.231) < 0.05 AND ABS(`z` - 109.724) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 67
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 64 AND `idx` = 0 AND `entry` = 10477 AND ABS(`x` - 215.032) < 0.05 AND ABS(`y` - 123.275) < 0.05 AND ABS(`z` - 109.733) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 65
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 62 AND `idx` = 0 AND `entry` = 10487 AND ABS(`x` - 198.665) < 0.05 AND ABS(`y` - 172.760) < 0.05 AND ABS(`z` - 109.879) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 63
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 60 AND `idx` = 3 AND `entry` = 10469 AND ABS(`x` - 210.321) < 0.05 AND ABS(`y` - 148.933) < 0.05 AND ABS(`z` - 109.807) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 63
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 60 AND `idx` = 2 AND `entry` = 10477 AND ABS(`x` - 210.077) < 0.05 AND ABS(`y` - 145.658) < 0.05 AND ABS(`z` - 109.817) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 63
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 60 AND `idx` = 1 AND `entry` = 10469 AND ABS(`x` - 213.422) < 0.05 AND ABS(`y` - 145.911) < 0.05 AND ABS(`z` - 109.723) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 63
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 60 AND `idx` = 0 AND `entry` = 11551 AND ABS(`x` - 219.244) < 0.05 AND ABS(`y` - 134.258) < 0.05 AND ABS(`z` - 109.723) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 61
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 58 AND `idx` = 2 AND `entry` = 10469 AND ABS(`x` - 237.077) < 0.05 AND ABS(`y` - 166.516) < 0.05 AND ABS(`z` - 109.729) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 61
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 58 AND `idx` = 1 AND `entry` = 10469 AND ABS(`x` - 242.655) < 0.05 AND ABS(`y` - 165.943) < 0.05 AND ABS(`z` - 109.739) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 61
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 58 AND `idx` = 0 AND `entry` = 10477 AND ABS(`x` - 243.902) < 0.05 AND ABS(`y` - 164.119) < 0.05 AND ABS(`z` - 109.742) < 0.05 AND `role` = 'pack';
UPDATE `ai_dungeon_step_unit` SET `seq` = 57
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 54 AND `idx` = 0 AND `entry` = 10487 AND ABS(`x` - 259.834) < 0.05 AND ABS(`y` - 164.623) < 0.05 AND ABS(`z` - 109.848) < 0.05 AND `role` = 'pack';
COMMIT;
