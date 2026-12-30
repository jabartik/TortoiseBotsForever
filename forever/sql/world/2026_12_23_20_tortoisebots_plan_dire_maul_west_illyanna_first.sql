-- dire_maul_west: map 429, 6 legs, 464 steps, 90 pull groups, 257 unit rows
-- Dire Maul West: Illyanna Ravenoak and Ferra before the -20 528 pack, core 0.1.43 (TBF #1265). Was 460 steps, 89 pull
-- groups, 255 unit rows. Four new rows in front of the pack's stand in leg 2 (seq 32-35: the stand at 6 540, the stand pull
-- of the two, the way back to the fight point 39.9 532.2, a full rest); the old rows from seq 32 on move up by four. Her
-- boss row stays and reads "boss down" at once. Step numbers below are those of the plan with this file, counted from 0:
-- step 234 is the new pull, step 238 the pack.
--
-- PLAYED 2 of 2 AS A SEGMENT, steps 229-246 (these rows as live edits, fresh instance each): 0 deaths, 0 wipes, 0 pauses.
--   Only Illyanna and Ferra came at step 234, and the pack's five (with their Cadaverous Worms) at step 238.
--   Settings: level 60 party (warrior tank, priest, mage, rogue, hunter), core 0.1.43, DungeonRunLosPull = 1,
--     DungeonRunStallGuards = 1, DungeonRunAutoCc = 0, DungeonRunStandPullPreCc = 0, PatrolGateDirection = 1,
--     PatrollerShotGate = 0, StandPullShotLosAhead = 0.
--   Potions: given at the setup only. Drunk per try: mana priest 4, hunter 4, mage 1; healing none.
-- FAILED once in a full run with these rows: wipe at step 234, Illyanna and Ferra walked into the party before the shot
--   (it depends on where they are on their lap).
-- NOT PROVEN for a full run, and not the steps after 246 with these rows.
-- Known weak place, not changed here: pull group 12 (step 336, step 332 before this file). Magister Kalendris joined it
--   once and the party wiped.
--
-- All or nothing: one guard over the whole plan's counts, leg 2's counts, and every column of leg 2 seq 31-37 and of their
-- unit rows. A second run, or any other state, changes nothing. One transaction. Never edit once applied; add a newer file.
START TRANSACTION;
SET @dmwi_old := (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 33 AND `kind` = 'pull' AND `param` = 50);
SET @dmwi_old := @dmwi_old = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west') = 460
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'dire_maul_west') = 255
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `leg` = 2) = 77
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'dire_maul_west' AND `leg` = 2) = 49
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 31 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (39.895)) < 0.005 AND ABS(`y` - (532.185)) < 0.005 AND ABS(`z` - (28.682)) < 0.005 AND ABS(`radius` - (0)) < 0.005 AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '' AND `comment` = 'path' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND `ledge` IS NULL AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_wait_s` IS NULL AND `patrol_clear_yd` IS NULL AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL AND `hook` IS NULL) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 32 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (10)) < 0.005 AND ABS(`y` - (528)) < 0.005 AND ABS(`z` - (29.005)) < 0.005 AND ABS(`radius` - (0)) < 0.005 AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '' AND `comment` = 'to: stand 25 yd east of the pack at -20 528 on the walk west (the path used to run through it; the boss stands 28 yd off)' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND `ledge` IS NULL AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_wait_s` IS NULL AND `patrol_clear_yd` IS NULL AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL AND `hook` IS NULL) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 33 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (-20.031)) < 0.005 AND ABS(`y` - (528.071)) < 0.005 AND ABS(`z` - (28.603)) < 0.005 AND ABS(`radius` - (8.5)) < 0.005 AND `item` = 0 AND `param` = 50 AND `door` = 0 AND `flags` = 8192 AND `timeout_s` = 0 AND `entries` = '11477,11476,11470,11469' AND `comment` = 'corridor five-unit pack at -20 528 (Skeletal/Rotting Highborne, Eldreth Seether and Sorcerers): stand pull from the stand before it (25 yd or more from the pack, the boss and Ferra), alone ; pulled before Illyanna, param 50 keeps her off (dmw-r3s-1456)' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND `ledge` IS NULL AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_wait_s` IS NULL AND `patrol_clear_yd` IS NULL AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL AND `hook` IS NULL) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 34 AND `kind` = 'rest' AND `entry` = 0 AND ABS(`x` - (10)) < 0.005 AND ABS(`y` - (528)) < 0.005 AND ABS(`z` - (29.005)) < 0.005 AND ABS(`radius` - (0)) < 0.005 AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `flags` = 1048576 AND `timeout_s` = 0 AND `entries` = '' AND `comment` = 'rest to the full lines before the next stand (no fight forward past the stand)' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND `ledge` IS NULL AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_wait_s` IS NULL AND `patrol_clear_yd` IS NULL AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL AND `hook` IS NULL) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 35 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (10)) < 0.005 AND ABS(`y` - (528)) < 0.005 AND ABS(`z` - (29.005)) < 0.005 AND ABS(`radius` - (0)) < 0.005 AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '' AND `comment` = 'Illyanna stand (the -20 pack dead first: dmw-r1s3-0756, dmw-r3s-1456)' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND `ledge` IS NULL AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_wait_s` IS NULL AND `patrol_clear_yd` IS NULL AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL AND `hook` IS NULL) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 36 AND `kind` = 'boss' AND `entry` = 11488 AND ABS(`x` - (-14.613)) < 0.005 AND ABS(`y` - (542.093)) < 0.005 AND ABS(`z` - (28.604)) < 0.005 AND ABS(`radius` - (0)) < 0.005 AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `flags` = 8192 AND `timeout_s` = 0 AND `entries` = '14308' AND `comment` = 'boss' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND `ledge` IS NULL AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_wait_s` IS NULL AND `patrol_clear_yd` IS NULL AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL AND `hook` IS NULL) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 37 AND `kind` = 'rest' AND `entry` = 0 AND ABS(`x` - (10)) < 0.005 AND ABS(`y` - (528)) < 0.005 AND ABS(`z` - (29.005)) < 0.005 AND ABS(`radius` - (0)) < 0.005 AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `flags` = 1048576 AND `timeout_s` = 0 AND `entries` = '' AND `comment` = 'rest to the full lines at Illyanna stand (dmw-w3-0552)' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND `ledge` IS NULL AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_wait_s` IS NULL AND `patrol_clear_yd` IS NULL AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL AND `hook` IS NULL) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 33 AND `idx` = 0 AND `entry` = 11476 AND ABS(`x` - (-25.198)) < 0.005 AND ABS(`y` - (529.969)) < 0.005 AND ABS(`z` - (28.603)) < 0.005 AND `role` = 'pack' AND `comment` = '') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 33 AND `idx` = 1 AND `entry` = 11469 AND ABS(`x` - (-19.829)) < 0.005 AND ABS(`y` - (529.807)) < 0.005 AND ABS(`z` - (28.603)) < 0.005 AND `role` = 'pack' AND `comment` = '') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 33 AND `idx` = 2 AND `entry` = 11477 AND ABS(`x` - (-15.352)) < 0.005 AND ABS(`y` - (529.897)) < 0.005 AND ABS(`z` - (28.602)) < 0.005 AND `role` = 'pack' AND `comment` = '') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 33 AND `idx` = 3 AND `entry` = 11470 AND ABS(`x` - (-17.616)) < 0.005 AND ABS(`y` - (525.302)) < 0.005 AND ABS(`z` - (28.602)) < 0.005 AND `role` = 'pack' AND `comment` = '') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 33 AND `idx` = 4 AND `entry` = 11470 AND ABS(`x` - (-22.158)) < 0.005 AND ABS(`y` - (525.38)) < 0.005 AND ABS(`z` - (28.602)) < 0.005 AND `role` = 'pack' AND `comment` = '') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 36 AND `idx` = 0 AND `entry` = 11488 AND ABS(`x` - (-14.613)) < 0.005 AND ABS(`y` - (542.093)) < 0.005 AND ABS(`z` - (28.604)) < 0.005 AND `role` = 'boss' AND `comment` = '') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 36 AND `idx` = 1 AND `entry` = 14308 AND ABS(`x` - (-11.665)) < 0.005 AND ABS(`y` - (544.295)) < 0.005 AND ABS(`z` - (28.605)) < 0.005 AND `role` = 'first' AND `comment` = '') = 1;
-- the rows from seq 32 on move up by four, the highest first (the key is plan, leg, seq)
UPDATE `ai_dungeon_step` SET `seq` = 80 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 76 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 79 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 75 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 78 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 74 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 77 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 73 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 76 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 72 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 75 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 71 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 74 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 70 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 73 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 69 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 72 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 68 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 71 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 67 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 70 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 66 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 69 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 65 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 68 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 64 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 67 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 63 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 66 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 62 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 65 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 61 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 64 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 60 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 63 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 59 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 62 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 58 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 61 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 57 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 60 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 56 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 59 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 55 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 58 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 54 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 57 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 53 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 56 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 52 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 55 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 51 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 54 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 50 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 53 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 49 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 52 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 48 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 51 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 47 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 50 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 46 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 49 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 45 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 48 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 44 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 47 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 43 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 46 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 42 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 45 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 41 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 44 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 40 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 43 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 39 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 42 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 38 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 41 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 37 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 40 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 36 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 39 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 35 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 38 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 34 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 37 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 33 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step` SET `seq` = 36 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 32 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 80 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 76 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 78 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 74 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 70 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 66 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 67 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 63 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 64 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 60 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 62 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 58 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 59 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 55 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 56 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 52 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 53 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 49 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 50 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 46 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 43 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 39 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 40 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 36 AND @dmwi_old = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 37 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 33 AND @dmwi_old = 1;
-- 83894272 = stand pull 8192 + no plain pull 16777216 + fight back at the row before the stand 67108864
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `flags`, `timeout_s`, `entries`, `comment`, `vendor`, `vendor_item`, `vendor_count`, `object_state`)
  SELECT 'dire_maul_west', 2, 32, 'move', 0, 6, 540, 28.7, 0, 0, 0, 0, 0, 0, '', 'stand for Illyanna 20084381: 23.7 yd from the east end of her lap, 23.6 yd from the -20 528 pack, 21.4 yd from group 16', 0, 0, 0, 0 FROM DUAL WHERE @dmwi_old = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `flags`, `timeout_s`, `entries`, `comment`, `vendor`, `vendor_item`, `vendor_count`, `object_state`)
  SELECT 'dire_maul_west', 2, 33, 'pull', 0, -17.289, 544.056, 28.605, 6.5, 0, 25, 0, 83894272, 0, '11488,14308', 'Illyanna and Ferra before the -20 528 pack: shot at the east end of her lap (800843810) - fought at 39.9 532.2, 55 yd from the pack', 0, 0, 0, 0 FROM DUAL WHERE @dmwi_old = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `flags`, `timeout_s`, `entries`, `comment`, `vendor`, `vendor_item`, `vendor_count`, `object_state`)
  SELECT 'dire_maul_west', 2, 34, 'move', 0, 39.895, 532.185, 28.682, 0, 0, 0, 0, 0, 0, '', 'back to the fight point, a rest row does not walk', 0, 0, 0, 0 FROM DUAL WHERE @dmwi_old = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `flags`, `timeout_s`, `entries`, `comment`, `vendor`, `vendor_item`, `vendor_count`, `object_state`)
  SELECT 'dire_maul_west', 2, 35, 'rest', 0, 39.895, 532.185, 28.682, 0, 0, 0, 0, 1048576, 0, '', 'full rest before the -20 528 pack (without it the pack alone wiped the party on 12-22)', 0, 0, 0, 0 FROM DUAL WHERE @dmwi_old = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'dire_maul_west', 2, 33, 0, 11488, -14.613, 542.093, 28.604, 'pack', '' FROM DUAL WHERE @dmwi_old = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'dire_maul_west', 2, 33, 1, 14308, -11.665, 544.295, 28.605, 'first', '' FROM DUAL WHERE @dmwi_old = 1;
COMMIT;
