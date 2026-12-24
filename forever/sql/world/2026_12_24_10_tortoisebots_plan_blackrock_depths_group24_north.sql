-- brd-41: Blackrock Depths leg 0 steps 41-44: a move to the north side, then pull group 24, then 25 (TBF #1265).
-- UNPROVEN: it waits for a live try.
-- Why: a wall lies between the step 40 fight and group 24; the pull from there runs about 150 yd round it.
-- Full run of 12-24: three pulls killed none of the four units and the run skipped the pack at step 41.
-- Four earlier runs cleared it on the same rows. New step 41 is a walked point of that run (414 -121),
-- 30 yd from the nearest unit of group 24, where the party stood out of combat with the pack alive.
-- Steps: 41 new move, 42 = old 41, 43 = old 42, 44 = old 44. The old move at step 43 (1.9 yd from 44) goes.
-- Counts stay: 958 steps, 928 unit rows. Guard 1 on the old rows, 0 on anything else; a second run changes nothing.
START TRANSACTION;
SET @rows_brd41 := (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND `seq` = 41 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (391.8)) < 0.005 AND ABS(`y` - (-148.98)) < 0.005 AND ABS(`z` - (-64.89)) < 0.005 AND ABS(`radius` - (12)) < 0.005 AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '8912,8921,8890' AND `comment` = 'pull group 24' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0);
SET @rows_brd41 := @rows_brd41 = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND `seq` = 42 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (362.54)) < 0.005 AND ABS(`y` - (-158.82)) < 0.005 AND ABS(`z` - (-64.87)) < 0.005 AND ABS(`radius` - (13)) < 0.005 AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '8890,8912' AND `comment` = 'pull group 25' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND `seq` = 43 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (357.333)) < 0.005 AND ABS(`y` - (-140)) < 0.005 AND ABS(`z` - (-64.865)) < 0.005 AND ABS(`radius` - (0)) < 0.005 AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '' AND `comment` = 'approach path' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND `seq` = 44 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (357.333)) < 0.005 AND ABS(`y` - (-138.133)) < 0.005 AND ABS(`z` - (-64.865)) < 0.005 AND ABS(`radius` - (0)) < 0.005 AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '' AND `comment` = 'approach path' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND `seq` = 41 AND `idx` = 0 AND `entry` = 8912 AND ABS(`x` - (395.502)) < 0.005 AND ABS(`y` - (-148.546)) < 0.005 AND ABS(`z` - (-64.866)) < 0.005) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND `seq` = 41 AND `idx` = 1 AND `entry` = 8912 AND ABS(`x` - (390.639)) < 0.005 AND ABS(`y` - (-149.944)) < 0.005 AND ABS(`z` - (-64.866)) < 0.005) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND `seq` = 41 AND `idx` = 2 AND `entry` = 8921 AND ABS(`x` - (387.224)) < 0.005 AND ABS(`y` - (-153.808)) < 0.005 AND ABS(`z` - (-64.949)) < 0.005) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND `seq` = 41 AND `idx` = 3 AND `entry` = 8890 AND ABS(`x` - (393.839)) < 0.005 AND ABS(`y` - (-143.637)) < 0.005 AND ABS(`z` - (-64.866)) < 0.005) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND `seq` = 42 AND `idx` = 0 AND `entry` = 8890 AND ABS(`x` - (367.161)) < 0.005 AND ABS(`y` - (-152.572)) < 0.005 AND ABS(`z` - (-64.866)) < 0.005) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND `seq` = 42 AND `idx` = 1 AND `entry` = 8912 AND ABS(`x` - (366.36)) < 0.005 AND ABS(`y` - (-159.031)) < 0.005 AND ABS(`z` - (-64.866)) < 0.005) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND `seq` = 42 AND `idx` = 2 AND `entry` = 8912 AND ABS(`x` - (360.983)) < 0.005 AND ABS(`y` - (-162.008)) < 0.005 AND ABS(`z` - (-64.866)) < 0.005) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND `seq` = 42 AND `idx` = 3 AND `entry` = 8890 AND ABS(`x` - (355.669)) < 0.005 AND ABS(`y` - (-161.649)) < 0.005 AND ABS(`z` - (-64.866)) < 0.005) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND `seq` BETWEEN 41 AND 44) = 8
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'blackrock_depths') = 958
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'blackrock_depths') = 928
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'blackrock_depths' AND `leg` = 0) = 74;
SELECT @rows_brd41 AS `guard_expect_1`;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND `seq` = 41 AND @rows_brd41 = 1;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND `seq` = 41 AND @rows_brd41 = 1;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND `seq` = 42 AND @rows_brd41 = 1;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND `seq` = 42 AND @rows_brd41 = 1;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND `seq` = 43 AND @rows_brd41 = 1;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND `seq` = 43 AND @rows_brd41 = 1;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND `seq` = 44 AND @rows_brd41 = 1;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND `seq` = 44 AND @rows_brd41 = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `flags`, `timeout_s`, `entries`, `comment`, `vendor`, `vendor_item`, `vendor_count`, `object_state`)
  SELECT 'blackrock_depths', 0, 41, 'move', 0, 414.19, -120.93, -65.05, 0, 0, 0, 0, 0, 0, '', 'brd-41: walk round to the north side before group 24', 0, 0, 0, 0 FROM DUAL WHERE @rows_brd41 = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `flags`, `timeout_s`, `entries`, `comment`, `vendor`, `vendor_item`, `vendor_count`, `object_state`)
  SELECT 'blackrock_depths', 0, 42, 'pull', 0, 391.8, -148.98, -64.89, 12, 0, 0, 0, 0, 0, '8912,8921,8890', 'pull group 24', 0, 0, 0, 0 FROM DUAL WHERE @rows_brd41 = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `flags`, `timeout_s`, `entries`, `comment`, `vendor`, `vendor_item`, `vendor_count`, `object_state`)
  SELECT 'blackrock_depths', 0, 43, 'pull', 0, 362.54, -158.82, -64.87, 13, 0, 0, 0, 0, 0, '8890,8912', 'pull group 25', 0, 0, 0, 0 FROM DUAL WHERE @rows_brd41 = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `flags`, `timeout_s`, `entries`, `comment`, `vendor`, `vendor_item`, `vendor_count`, `object_state`)
  SELECT 'blackrock_depths', 0, 44, 'move', 0, 357.333, -138.133, -64.865, 0, 0, 0, 0, 0, 0, '', 'approach path', 0, 0, 0, 0 FROM DUAL WHERE @rows_brd41 = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'blackrock_depths', 0, 42, 0, 8912, 395.502, -148.546, -64.866, 'pack', '' FROM DUAL WHERE @rows_brd41 = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'blackrock_depths', 0, 42, 1, 8912, 390.639, -149.944, -64.866, 'pack', '' FROM DUAL WHERE @rows_brd41 = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'blackrock_depths', 0, 42, 2, 8921, 387.224, -153.808, -64.949, 'pack', '' FROM DUAL WHERE @rows_brd41 = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'blackrock_depths', 0, 42, 3, 8890, 393.839, -143.637, -64.866, 'pack', '' FROM DUAL WHERE @rows_brd41 = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'blackrock_depths', 0, 43, 0, 8890, 367.161, -152.572, -64.866, 'pack', '' FROM DUAL WHERE @rows_brd41 = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'blackrock_depths', 0, 43, 1, 8912, 366.36, -159.031, -64.866, 'pack', '' FROM DUAL WHERE @rows_brd41 = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'blackrock_depths', 0, 43, 2, 8912, 360.983, -162.008, -64.866, 'pack', '' FROM DUAL WHERE @rows_brd41 = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'blackrock_depths', 0, 43, 3, 8890, 355.669, -161.649, -64.866, 'pack', '' FROM DUAL WHERE @rows_brd41 = 1;
COMMIT;
