-- shadowfang_keep: map 33, 10 legs, 319 steps, 64 pull groups, 138 unit rows
-- Shadowfang Keep leg 0: the two packs on the way to pull group 1 come before it, core 0.1.43 (TBF #1265). The way to that
-- pack is 168 yd long and passes leg 5 pull groups 9 and 8; each of its three pulls ended in a fight with one of them and
-- the row was skipped. Leg 5 seq 90 and 89 move to leg 0 seq 3 and 4, the old leg 0 seq 3 comes first (seq 2), the old
-- seq 2 becomes seq 5 and Rethilgore's boss row seq 6. No row is added or removed; legs 1-5 count 2 steps later, legs 6-9
-- keep their step numbers. Applies on top of 2026_12_23_26.
--
-- PLAYED (these rows as live edits, fresh instance each): steps 0-39 3 of 3, and one FULL RUN to the end: 319 of 319
--   steps, 64 of 64 pulls, 8 of 8 bosses, 64 minutes, 0 deaths, 0 wipes, 0 pauses, 0 helps, no skipped pack.
--   Level 24 party (warrior tank, priest, mage, rogue, marksmanship hunter).
--     Settings: core 0.1.43, DungeonRunLosPull = 1, DungeonRunStallGuards = 1, DungeonRunLowKillFirstPct = 35,
--     DungeonRunAutoCc = 0, DungeonRunStandPullPreCc = 0, DungeonRunMaxMinutes = 720, StandPullShotLosAhead = 0,
--     PatrollerShotGate = 0, PatrolGateDirection = 1, the other TortoiseBots.Run keys of the proof set on.
--     DeferredOpenAnyStep = 1.
--   Potions drunk in the full run: mana 27 (priest 14, mage 3, hunter 10), healing none. The lowest health was 28 %, and
--     the priest's mana fell to 2 % at Arugal.
--
-- All or nothing: one guard over every column of every step and unit row this file moves, and over the plan's, leg 0's and
-- leg 5's counts. A second run, or any other state, changes nothing. One transaction. Never edit once applied; add a newer file.
START TRANSACTION;
SET @sfk2_old := (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'shadowfang_keep' AND `leg` = 0 AND `seq` = 2 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (-241.88)) < 0.005 AND ABS(`y` - (2120.26)) < 0.005 AND ABS(`z` - (87.05)) < 0.005 AND ABS(`radius` - (14)) < 0.005 AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '3861,2110,3851' AND `comment` = 'pull group 1' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND `ledge` IS NULL AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_wait_s` IS NULL AND `patrol_clear_yd` IS NULL AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL AND `hook` IS NULL);
SET @sfk2_old := @sfk2_old = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'shadowfang_keep' AND `leg` = 0 AND `seq` = 3 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (-210.07)) < 0.005 AND ABS(`y` - (2102.48)) < 0.005 AND ABS(`z` - (76.98)) < 0.005 AND ABS(`radius` - (12.9)) < 0.005 AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '3861,3851' AND `comment` = 'pull group 3' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND `ledge` IS NULL AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_wait_s` IS NULL AND `patrol_clear_yd` IS NULL AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL AND `hook` IS NULL) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'shadowfang_keep' AND `leg` = 0 AND `seq` = 4 AND `kind` = 'boss' AND `entry` = 3914 AND ABS(`x` - (-252.091)) < 0.005 AND ABS(`y` - (2123.11)) < 0.005 AND ABS(`z` - (81.179)) < 0.005 AND ABS(`radius` - (0)) < 0.005 AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '3861,3851' AND `comment` = 'boss' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND `ledge` IS NULL AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_wait_s` IS NULL AND `patrol_clear_yd` IS NULL AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL AND `hook` IS NULL) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'shadowfang_keep' AND `leg` = 5 AND `seq` = 89 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (-200.3)) < 0.005 AND ABS(`y` - (2132.94)) < 0.005 AND ABS(`z` - (84.57)) < 0.005 AND ABS(`radius` - (17)) < 0.005 AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '3861,2110,3851' AND `comment` = 'pull group 8' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND `ledge` IS NULL AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_wait_s` IS NULL AND `patrol_clear_yd` IS NULL AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL AND `hook` IS NULL) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'shadowfang_keep' AND `leg` = 5 AND `seq` = 90 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (-201.35)) < 0.005 AND ABS(`y` - (2114.15)) < 0.005 AND ABS(`z` - (81.14)) < 0.005 AND ABS(`radius` - (10)) < 0.005 AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '3861,3851' AND `comment` = 'pull group 9' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND `ledge` IS NULL AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_wait_s` IS NULL AND `patrol_clear_yd` IS NULL AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL AND `hook` IS NULL) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'shadowfang_keep' AND `leg` = 0 AND `seq` = 2 AND `idx` = 0 AND `entry` = 3861 AND ABS(`x` - (-236.623)) < 0.005 AND ABS(`y` - (2118.53)) < 0.005 AND ABS(`z` - (87.085)) < 0.005 AND `role` = 'pack' AND `comment` = '') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'shadowfang_keep' AND `leg` = 0 AND `seq` = 2 AND `idx` = 1 AND `entry` = 2110 AND ABS(`x` - (-239.673)) < 0.005 AND ABS(`y` - (2109.73)) < 0.005 AND ABS(`z` - (87.092)) < 0.005 AND `role` = 'pack' AND `comment` = '') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'shadowfang_keep' AND `leg` = 0 AND `seq` = 2 AND `idx` = 2 AND `entry` = 3851 AND ABS(`x` - (-246.827)) < 0.005 AND ABS(`y` - (2115.07)) < 0.005 AND ABS(`z` - (87.096)) < 0.005 AND `role` = 'pack' AND `comment` = '') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'shadowfang_keep' AND `leg` = 0 AND `seq` = 2 AND `idx` = 3 AND `entry` = 3851 AND ABS(`x` - (-243.039)) < 0.005 AND ABS(`y` - (2129.03)) < 0.005 AND ABS(`z` - (87.096)) < 0.005 AND `role` = 'pack' AND `comment` = '') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'shadowfang_keep' AND `leg` = 0 AND `seq` = 3 AND `idx` = 0 AND `entry` = 3861 AND ABS(`x` - (-212.892)) < 0.005 AND ABS(`y` - (2102.81)) < 0.005 AND ABS(`z` - (76.977)) < 0.005 AND `role` = 'pack' AND `comment` = '') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'shadowfang_keep' AND `leg` = 0 AND `seq` = 3 AND `idx` = 1 AND `entry` = 3851 AND ABS(`x` - (-207.244)) < 0.005 AND ABS(`y` - (2102.16)) < 0.005 AND ABS(`z` - (76.977)) < 0.005 AND `role` = 'pack' AND `comment` = '') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'shadowfang_keep' AND `leg` = 0 AND `seq` = 4 AND `idx` = 0 AND `entry` = 3914 AND ABS(`x` - (-253.291)) < 0.005 AND ABS(`y` - (2121.53)) < 0.005 AND ABS(`z` - (81.263)) < 0.005 AND `role` = 'boss' AND `comment` = '') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'shadowfang_keep' AND `leg` = 0 AND `seq` = 4 AND `idx` = 1 AND `entry` = 3861 AND ABS(`x` - (-258.757)) < 0.005 AND ABS(`y` - (2121.37)) < 0.005 AND ABS(`z` - (81.263)) < 0.005 AND `role` = 'first' AND `comment` = '') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'shadowfang_keep' AND `leg` = 0 AND `seq` = 4 AND `idx` = 2 AND `entry` = 3851 AND ABS(`x` - (-246.705)) < 0.005 AND ABS(`y` - (2136.28)) < 0.005 AND ABS(`z` - (81.263)) < 0.005 AND `role` = 'first' AND `comment` = '') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'shadowfang_keep' AND `leg` = 5 AND `seq` = 89 AND `idx` = 0 AND `entry` = 3861 AND ABS(`x` - (-204.481)) < 0.005 AND ABS(`y` - (2139.15)) < 0.005 AND ABS(`z` - (86.583)) < 0.005 AND `role` = 'pack' AND `comment` = '') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'shadowfang_keep' AND `leg` = 5 AND `seq` = 89 AND `idx` = 1 AND `entry` = 2110 AND ABS(`x` - (-205.049)) < 0.005 AND ABS(`y` - (2135.94)) < 0.005 AND ABS(`z` - (86.5)) < 0.005 AND `role` = 'pack' AND `comment` = '') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'shadowfang_keep' AND `leg` = 5 AND `seq` = 89 AND `idx` = 2 AND `entry` = 3851 AND ABS(`x` - (-206.364)) < 0.005 AND ABS(`y` - (2130.33)) < 0.005 AND ABS(`z` - (86.584)) < 0.005 AND `role` = 'pack' AND `comment` = '') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'shadowfang_keep' AND `leg` = 5 AND `seq` = 89 AND `idx` = 3 AND `entry` = 3851 AND ABS(`x` - (-194.589)) < 0.005 AND ABS(`y` - (2133.5)) < 0.005 AND ABS(`z` - (81.584)) < 0.005 AND `role` = 'pack' AND `comment` = '') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'shadowfang_keep' AND `leg` = 5 AND `seq` = 89 AND `idx` = 4 AND `entry` = 3861 AND ABS(`x` - (-191.003)) < 0.005 AND ABS(`y` - (2125.8)) < 0.005 AND ABS(`z` - (81.585)) < 0.005 AND `role` = 'pack' AND `comment` = '') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'shadowfang_keep' AND `leg` = 5 AND `seq` = 90 AND `idx` = 0 AND `entry` = 3861 AND ABS(`x` - (-197.316)) < 0.005 AND ABS(`y` - (2111.16)) < 0.005 AND ABS(`z` - (81.14)) < 0.005 AND `role` = 'pack' AND `comment` = '') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'shadowfang_keep' AND `leg` = 5 AND `seq` = 90 AND `idx` = 1 AND `entry` = 3851 AND ABS(`x` - (-205.378)) < 0.005 AND ABS(`y` - (2117.15)) < 0.005 AND ABS(`z` - (81.138)) < 0.005 AND `role` = 'pack' AND `comment` = '') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'shadowfang_keep') = 319
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'shadowfang_keep' AND `leg` = 0) = 5
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'shadowfang_keep' AND `leg` = 5) = 91
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'shadowfang_keep') = 138
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'shadowfang_keep' AND `leg` = 0) = 10
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'shadowfang_keep' AND `leg` = 5) = 20;
UPDATE `ai_dungeon_step` SET `seq` = 102 WHERE `plan` = 'shadowfang_keep' AND `leg` = 0 AND `seq` = 2 AND @sfk2_old = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 102 WHERE `plan` = 'shadowfang_keep' AND `leg` = 0 AND `seq` = 2 AND @sfk2_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 103 WHERE `plan` = 'shadowfang_keep' AND `leg` = 0 AND `seq` = 3 AND @sfk2_old = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 103 WHERE `plan` = 'shadowfang_keep' AND `leg` = 0 AND `seq` = 3 AND @sfk2_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 104 WHERE `plan` = 'shadowfang_keep' AND `leg` = 0 AND `seq` = 4 AND @sfk2_old = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 104 WHERE `plan` = 'shadowfang_keep' AND `leg` = 0 AND `seq` = 4 AND @sfk2_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 2 WHERE `plan` = 'shadowfang_keep' AND `leg` = 0 AND `seq` = 103 AND @sfk2_old = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 2 WHERE `plan` = 'shadowfang_keep' AND `leg` = 0 AND `seq` = 103 AND @sfk2_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 5 WHERE `plan` = 'shadowfang_keep' AND `leg` = 0 AND `seq` = 102 AND @sfk2_old = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 5 WHERE `plan` = 'shadowfang_keep' AND `leg` = 0 AND `seq` = 102 AND @sfk2_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 6 WHERE `plan` = 'shadowfang_keep' AND `leg` = 0 AND `seq` = 104 AND @sfk2_old = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 6 WHERE `plan` = 'shadowfang_keep' AND `leg` = 0 AND `seq` = 104 AND @sfk2_old = 1;
UPDATE `ai_dungeon_step` SET `leg` = 0, `seq` = 3 WHERE `plan` = 'shadowfang_keep' AND `leg` = 5 AND `seq` = 90 AND @sfk2_old = 1;
UPDATE `ai_dungeon_step_unit` SET `leg` = 0, `seq` = 3 WHERE `plan` = 'shadowfang_keep' AND `leg` = 5 AND `seq` = 90 AND @sfk2_old = 1;
UPDATE `ai_dungeon_step` SET `leg` = 0, `seq` = 4 WHERE `plan` = 'shadowfang_keep' AND `leg` = 5 AND `seq` = 89 AND @sfk2_old = 1;
UPDATE `ai_dungeon_step_unit` SET `leg` = 0, `seq` = 4 WHERE `plan` = 'shadowfang_keep' AND `leg` = 5 AND `seq` = 89 AND @sfk2_old = 1;
COMMIT;
