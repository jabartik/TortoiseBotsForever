-- the_shapers_terrace: map 3001, 6 legs, 197 steps, 172 pull groups, 341 unit rows
-- The Shaper's Terrace: the dry way comes before pull group 13, and group 11 before group 8, core 0.1.43 (TBF #1265).
-- No count changes: in leg 1 the two move rows and the two pulls at their end come before group 13 (seq 18-21 become
-- 17-20, seq 17 becomes 21); in leg 5 seq 9 and seq 12 change places.
--
-- PLAYED 4 of 4 AS SEGMENTS (these rows as live edits, fresh instance each): steps 90-101 2 of 2 and steps 178-190 2 of 2
--   (run from step 176), 0 deaths, 0 wipes, 0 pauses.
--   Level 60 party (warrior tank, priest, mage, rogue, marksmanship hunter).
--     Settings: core 0.1.43, DungeonRunLosPull = 1, DungeonRunStallGuards = 1, DungeonRunLowKillFirstPct = 35,
--     DungeonRunAutoCc = 0, DungeonRunStandPullPreCc = 0, DungeonRunMaxMinutes = 720, StandPullShotLosAhead = 0,
--     PatrollerShotGate = 0, PatrolGateDirection = 1, the other TortoiseBots.Run keys of the proof set on.
--     DeferredOpenAnyStep = 1.
--   Potions drunk per try: mana 5, 5, 8 and 10; healing none. Healer mana down to 17 % once (steps 178-190).
-- NOT PROVEN for a full run, and not the steps outside those two segments.
--
-- All or nothing: one guard over every column of every step and unit row this file changes or moves, and over the plan's and
-- the legs' counts. A second run, or any other state, changes nothing. One transaction. Never edit once applied; add a newer file.
START TRANSACTION;
SET @shaper_old := (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 17 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (-5789.94)) < 0.005 AND ABS(`y` - (-1117.14)) < 0.005 AND ABS(`z` - (10.32)) < 0.005 AND ABS(`radius` - (13.8)) < 0.005 AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '253214,261786' AND `comment` = 'pull group 13' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND `ledge` IS NULL AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_wait_s` IS NULL AND `patrol_clear_yd` IS NULL AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL AND `hook` IS NULL);
SET @shaper_old := @shaper_old = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 18 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (-5783)) < 0.005 AND ABS(`y` - (-1245)) < 0.005 AND ABS(`z` - (-6)) < 0.005 AND ABS(`radius` - (0)) < 0.005 AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '' AND `comment` = 'via: dry way round the tar pool (step 96; the straight way to the pull group 14 pack crosses it)' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND `ledge` IS NULL AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_wait_s` IS NULL AND `patrol_clear_yd` IS NULL AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL AND `hook` IS NULL) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 19 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (-5788)) < 0.005 AND ABS(`y` - (-1196)) < 0.005 AND ABS(`z` - (-5.99)) < 0.005 AND ABS(`radius` - (0)) < 0.005 AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '' AND `comment` = 'via: dry approach to the pull group 14 pack from the south-east (step 97)' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND `ledge` IS NULL AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_wait_s` IS NULL AND `patrol_clear_yd` IS NULL AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL AND `hook` IS NULL) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 20 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (-5808)) < 0.005 AND ABS(`y` - (-1192)) < 0.005 AND ABS(`z` - (-5.55)) < 0.005 AND ABS(`radius` - (10)) < 0.005 AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '262027' AND `comment` = 'pull group 14' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND `ledge` IS NULL AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_wait_s` IS NULL AND `patrol_clear_yd` IS NULL AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL AND `hook` IS NULL) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 21 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (-5813.41)) < 0.005 AND ABS(`y` - (-1201.07)) < 0.005 AND ABS(`z` - (-5.47)) < 0.005 AND ABS(`radius` - (15)) < 0.005 AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '262027' AND `comment` = 'pull group 17' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND `ledge` IS NULL AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_wait_s` IS NULL AND `patrol_clear_yd` IS NULL AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL AND `hook` IS NULL) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 17 AND `idx` = 0 AND `entry` = 253214 AND ABS(`x` - (-5787.53)) < 0.005 AND ABS(`y` - (-1114.25)) < 0.005 AND ABS(`z` - (10.14)) < 0.005 AND `role` = 'pack' AND `comment` = '') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 17 AND `idx` = 1 AND `entry` = 261786 AND ABS(`x` - (-5792.36)) < 0.005 AND ABS(`y` - (-1120.03)) < 0.005 AND ABS(`z` - (10.505)) < 0.005 AND `role` = 'pack' AND `comment` = '') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 20 AND `idx` = 0 AND `entry` = 262027 AND ABS(`x` - (-5798.7)) < 0.005 AND ABS(`y` - (-1191.08)) < 0.005 AND ABS(`z` - (-6.053)) < 0.005 AND `role` = 'pack' AND `comment` = '') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 21 AND `idx` = 0 AND `entry` = 262027 AND ABS(`x` - (-5817.94)) < 0.005 AND ABS(`y` - (-1199.13)) < 0.005 AND ABS(`z` - (-4.994)) < 0.005 AND `role` = 'pack' AND `comment` = '') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 21 AND `idx` = 1 AND `entry` = 262027 AND ABS(`x` - (-5808.87)) < 0.005 AND ABS(`y` - (-1203)) < 0.005 AND ABS(`z` - (-5.955)) < 0.005 AND `role` = 'pack' AND `comment` = '') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'the_shapers_terrace' AND `leg` = 5 AND `seq` = 9 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (-5628.62)) < 0.005 AND ABS(`y` - (-1462.43)) < 0.005 AND ABS(`z` - (38.12)) < 0.005 AND ABS(`radius` - (10)) < 0.005 AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '261944' AND `comment` = 'pull group 8' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND `ledge` IS NULL AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_wait_s` IS NULL AND `patrol_clear_yd` IS NULL AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL AND `hook` IS NULL) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'the_shapers_terrace' AND `leg` = 5 AND `seq` = 12 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (-5733.01)) < 0.005 AND ABS(`y` - (-1592.33)) < 0.005 AND ABS(`z` - (37.19)) < 0.005 AND ABS(`radius` - (10)) < 0.005 AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '272317' AND `comment` = 'pull group 11' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND `ledge` IS NULL AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_wait_s` IS NULL AND `patrol_clear_yd` IS NULL AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL AND `hook` IS NULL) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'the_shapers_terrace' AND `leg` = 5 AND `seq` = 9 AND `idx` = 0 AND `entry` = 261944 AND ABS(`x` - (-5628.62)) < 0.005 AND ABS(`y` - (-1462.43)) < 0.005 AND ABS(`z` - (38.12)) < 0.005 AND `role` = 'pack' AND `comment` = '') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'the_shapers_terrace' AND `leg` = 5 AND `seq` = 12 AND `idx` = 0 AND `entry` = 272317 AND ABS(`x` - (-5733.01)) < 0.005 AND ABS(`y` - (-1592.33)) < 0.005 AND ABS(`z` - (37.188)) < 0.005 AND `role` = 'pack' AND `comment` = '') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'the_shapers_terrace') = 197
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1) = 32
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'the_shapers_terrace' AND `leg` = 5) = 23
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'the_shapers_terrace') = 341
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1) = 48
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'the_shapers_terrace' AND `leg` = 5) = 31;
-- leg 1
-- the rows move (the key is plan, leg, seq)
UPDATE `ai_dungeon_step` SET `seq` = 917 WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 17 AND @shaper_old = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 917 WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 17 AND @shaper_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 918 WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 18 AND @shaper_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 919 WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 19 AND @shaper_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 920 WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 20 AND @shaper_old = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 920 WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 20 AND @shaper_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 921 WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 21 AND @shaper_old = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 921 WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 21 AND @shaper_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 21 WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 917 AND @shaper_old = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 21 WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 917 AND @shaper_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 17 WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 918 AND @shaper_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 18 WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 919 AND @shaper_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 19 WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 920 AND @shaper_old = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 19 WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 920 AND @shaper_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 20 WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 921 AND @shaper_old = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 20 WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 921 AND @shaper_old = 1;
-- changed rows
-- leg 5
-- the rows move (the key is plan, leg, seq)
UPDATE `ai_dungeon_step` SET `seq` = 909 WHERE `plan` = 'the_shapers_terrace' AND `leg` = 5 AND `seq` = 9 AND @shaper_old = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 909 WHERE `plan` = 'the_shapers_terrace' AND `leg` = 5 AND `seq` = 9 AND @shaper_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 912 WHERE `plan` = 'the_shapers_terrace' AND `leg` = 5 AND `seq` = 12 AND @shaper_old = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 912 WHERE `plan` = 'the_shapers_terrace' AND `leg` = 5 AND `seq` = 12 AND @shaper_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 12 WHERE `plan` = 'the_shapers_terrace' AND `leg` = 5 AND `seq` = 909 AND @shaper_old = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 12 WHERE `plan` = 'the_shapers_terrace' AND `leg` = 5 AND `seq` = 909 AND @shaper_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 9 WHERE `plan` = 'the_shapers_terrace' AND `leg` = 5 AND `seq` = 912 AND @shaper_old = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 9 WHERE `plan` = 'the_shapers_terrace' AND `leg` = 5 AND `seq` = 912 AND @shaper_old = 1;
-- changed rows
COMMIT;
